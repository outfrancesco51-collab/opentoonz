# Verify a packaged OpenToonz folder can actually start, and repair it.
# Usage: verify-package.ps1 -PackageDir artifact [-SmokeSeconds 20]
#
# Why: Release Windows run 51301867500 smoke-launched Opentoonz.exe and it
# exited immediately with -1073741515 = 0xC0000135 STATUS_DLL_NOT_FOUND.
# The old script only checked a short required-files list, so the missing
# DLL was never named. This version:
#   1. fetches vc_redist.x64.exe if absent (fetch-vc-redist.ps1);
#   2. copies the MSVC runtime DLLs app-local from the Visual Studio
#      redistributable folder (msvcp140/vcruntime140/vcruntime140_1/
#      concrt140/vcomp140);
#   3. re-runs windeployqt (when QT_PATH is set) so every Qt DLL/plugin
#      the exe imports is present, not only Qt5Core/Gui/Widgets;
#   4. walks the PE import table of Opentoonz.exe and, recursively, of
#      every DLL in the package, resolving each imported DLL against
#      the package folder and System32. Anything unresolved is searched
#      in known build/third-party locations and copied into the package
#      (logged); anything still unresolved fails the job NAMING the DLL
#      and the binary that imports it;
#   5. repairs the stuff layout (portable mode reads portablestuff\, NOT
#      stuff\: tenv.cpp getStuffDir) and qt.conf plugin prefix;
#   6. runs --version / --self-check-float first (pre-QApplication in
#      main.cpp: isolates DLL/static-init from Qt platform/OpenGL), then
#      GUI smoke with QT_DEBUG_PLUGINS=1, captured stdout/stderr,
#      QT_QPA_PLATFORM=offscreen (software GL) falling back to windows
#      (ANGLE/WARP), polling timeout, and the Application event log on
#      failure. Release run 51307411412 died here with -1073740771 =
#      0xC000041D STATUS_FATAL_USER_CALLBACK_EXCEPTION after printing
#      "[config] root=...\dist\OpenToonzNext\stuff" with DLLs OK: that
#      code is an unhandled exception inside a user callback (Qt
#      platform/OpenGL/Wintab on a headless runner), not a missing DLL
#      (0xC0000135) and not a stuff-not-found fatalError (clean exit).
# It runs before Inno Setup in the release workflow, so repairs land in
# the installer too. OPENTOONZ_SKIP_VCREDIST_FETCH=1 skips step 1,
# OPENTOONZ_SKIP_DLL_REPAIR=1 only reports missing DLLs, copies nothing.
param(
    [Parameter(Mandatory = $true)][string]$PackageDir,
    [int]$SmokeSeconds = 20
)
$ErrorActionPreference = 'Stop'
$pkg = (Resolve-Path $PackageDir).Path

# --- 1. vc_redist.x64.exe -------------------------------------------------
if (-not (Test-Path (Join-Path $pkg 'vc_redist.x64.exe')) -and
    $env:OPENTOONZ_SKIP_VCREDIST_FETCH -ne '1') {
    $fetch = Join-Path $PSScriptRoot 'fetch-vc-redist.ps1'
    & powershell -ExecutionPolicy Bypass -File $fetch -PackageDir $pkg
    if ($LASTEXITCODE -ne 0) {
        Write-Host 'MISSING from package: vc_redist.x64.exe (fetch failed)'
        exit 1
    }
}

# --- helpers ---------------------------------------------------------------
function Get-PeImports([string]$Path) {
    # Pure-PowerShell PE import-table reader (no dumpbin dependency).
    try { $b = [System.IO.File]::ReadAllBytes($Path) } catch { return @() }
    if ($b.Length -lt 0x40 -or $b[0] -ne 0x4D -or $b[1] -ne 0x5A) { return @() }
    $pe = [BitConverter]::ToInt32($b, 0x3C)
    if ($pe -lt 0 -or $pe + 24 -gt $b.Length) { return @() }
    if ($b[$pe] -ne 0x50 -or $b[$pe + 1] -ne 0x45) { return @() }
    $sections = [BitConverter]::ToUInt16($b, $pe + 6)
    $optSize = [BitConverter]::ToUInt16($b, $pe + 20)
    $opt = $pe + 24
    $magic = [BitConverter]::ToUInt16($b, $opt)
    $dd = $opt + $(if ($magic -eq 0x20B) { 112 } else { 96 })
    if ($dd + 16 -gt $b.Length) { return @() }
    $importRva = [BitConverter]::ToUInt32($b, $dd + 8)
    if ($importRva -eq 0) { return @() }
    $secTable = $opt + $optSize
    $convert = {
        param([uint32]$rva)
        for ($i = 0; $i -lt $sections; $i++) {
            $s = $secTable + 40 * $i
            if ($s + 40 -gt $b.Length) { break }
            $vsize = [BitConverter]::ToUInt32($b, $s + 8)
            $vaddr = [BitConverter]::ToUInt32($b, $s + 12)
            $rawSize = [BitConverter]::ToUInt32($b, $s + 16)
            $rawPtr = [BitConverter]::ToUInt32($b, $s + 20)
            $span = [Math]::Max([long]$vsize, [long]$rawSize)
            if ([long]$rva -ge [long]$vaddr -and
                [long]$rva -lt [long]$vaddr + $span) {
                $off = [long]$rawPtr + ([long]$rva - [long]$vaddr)
                if ($off -lt 0 -or $off -ge [long]$b.Length) { return -1 }
                return [int]$off
            }
        }
        return -1
    }
    $names = @()
    $desc = & $convert $importRva
    if ($desc -lt 0) { return @() }
    while ($desc + 20 -le $b.Length) {
        $nameRva = [BitConverter]::ToUInt32($b, $desc + 12)
        if ($nameRva -eq 0) { break }
        $off = & $convert $nameRva
        if ($off -ge 0 -and $off -lt $b.Length) {
            $end = $off
            while ($end -lt $b.Length -and $b[$end] -ne 0) { $end++ }
            $names += [System.Text.Encoding]::ASCII.GetString($b, $off, $end - $off)
        }
        $desc += 20
    }
    return $names
}

$repair = $env:OPENTOONZ_SKIP_DLL_REPAIR -ne '1'
# Qt may be exposed as QT_PATH, Qt5_DIR/Qt6_DIR (...\lib\cmake\Qt5), or
# only exist at a standard aqtinstall location; the release step does not
# always inherit the build step's env. Discover all of them so Qt DLLs
# resolve from Qt instead of being reported MISSING (run 51328087335).
$qtRoots = @()
foreach ($v in $env:QT_PATH, $env:Qt5_DIR, $env:Qt6_DIR, $env:QTDIR) {
    if ($v) {
        $qtRoots += $v
        $up = $v
        foreach ($i in 1..3) {
            if (-not $up) { break }
            $up = Split-Path $up -Parent
            if ($up) { $qtRoots += $up }
        }
    }
}
$qtRoots += @('C:\Qt', 'C:\local\Qt', (Join-Path $PWD 'Qt'))
$searchRoots = @()
foreach ($q in $qtRoots) {
    if ($q -and (Test-Path $q)) {
        $searchRoots += (Join-Path $q 'bin')
        $searchRoots += $q
    }
}
$searchRoots += @(
    'C:\tools\opencv\build\x64\vc16\bin',
    (Join-Path $PWD 'thirdparty'),
    (Join-Path $PWD 'toonz\build\RelWithDebInfo'),
    'C:\local'
)
$crtDirs = @()
foreach ($vs in 'Enterprise', 'Professional', 'Community', 'BuildTools') {
    $redist = "C:\Program Files\Microsoft Visual Studio\2022\$vs\VC\Redist\MSVC"
    if (Test-Path $redist) {
        foreach ($ver in Get-ChildItem $redist -Directory -ErrorAction SilentlyContinue) {
            foreach ($crt in 'Microsoft.VC143.CRT', 'Microsoft.VC142.CRT') {
                $d = Join-Path $ver.FullName "x64\$crt"
                if (Test-Path $d) { $crtDirs += $d }
            }
        }
    }
}
$searchRoots += $crtDirs

function Find-Dll([string]$Name) {
    foreach ($root in $searchRoots) {
        if (-not $root -or -not (Test-Path $root)) { continue }
        $hit = Get-ChildItem -Path $root -Filter $Name -Recurse -File `
            -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($hit) { return $hit.FullName }
    }
    return $null
}

# --- 2. MSVC runtime DLLs, app-local --------------------------------------
foreach ($dll in 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll',
                  'concrt140.dll', 'vcomp140.dll') {
    if (Test-Path (Join-Path $pkg $dll)) { continue }
    $src = Find-Dll $dll
    if ($src -and $repair) {
        Copy-Item $src (Join-Path $pkg $dll) -Force
        Write-Host "RUNTIME app-local: $dll copied from $src"
    } elseif (-not $src) {
        Write-Host "RUNTIME not found on runner: $dll (vc_redist will cover it)"
    }
}

# --- 3. windeployqt, complete ---------------------------------------------
$deploy = $null
foreach ($root in $searchRoots) {
    if (-not $root -or -not (Test-Path $root -ErrorAction SilentlyContinue)) { continue }
    $cand = Join-Path $root 'windeployqt.exe'
    if (Test-Path $cand) { $deploy = $cand; break }
    $cand = Join-Path $root 'bin\windeployqt.exe'
    if (Test-Path $cand) { $deploy = $cand; break }
}
if ($deploy) {
    if (Test-Path $deploy) {
        Write-Host "Running windeployqt: $deploy"
        & $deploy (Join-Path $pkg 'Opentoonz.exe') --opengl --compiler-runtime
        if ($LASTEXITCODE -ne 0) {
            Write-Host "windeployqt exited $LASTEXITCODE (continuing to import scan)"
        }
    }
}


# --- 3b. stuff layout + qt.conf --------------------------------------------
# Portable detection (tenv.cpp): portablestuff\ beside the exe / in the
# working directory, containing config\ profiles\ library\ (the repo's
# stuff\ tree copied INTO portablestuff\). A package carrying stuff\ at
# the root, or portablestuff\stuff\ nested, makes the app resolve its
# root to ...\stuff and run with the wrong tree. Repair both shapes.
$portable = Join-Path $pkg 'portablestuff'
$stuffSrc = $null
if (Test-Path (Join-Path $pkg 'stuff\config')) { $stuffSrc = Join-Path $pkg 'stuff' }
elseif (Test-Path (Join-Path $portable 'stuff\config')) { $stuffSrc = Join-Path $portable 'stuff' }
if ($stuffSrc -and -not (Test-Path (Join-Path $portable 'config'))) {
    Write-Host "STUFF LAYOUT REPAIR: copying $stuffSrc\* into portablestuff\ (app reads portablestuff, not stuff)"
    New-Item -ItemType Directory -Force $portable | Out-Null
    Copy-Item (Join-Path $stuffSrc '*') $portable -Recurse -Force
}
Write-Host "[config] root=$portable (expected portable stuff root)"

# qt.conf: an absolute Prefix left by the build machine points Qt plugin
# search at a path that does not exist on user machines / other runners.
# Pin it to the package folder; windeployqt layout is platforms\, etc.
$qtConf = Join-Path $pkg 'qt.conf'
$qtConfBody = "[Paths]`r`nPrefix=.`r`nPlugins=.`r`n"
if (-not (Test-Path $qtConf)) {
    Set-Content -Path $qtConf -Value $qtConfBody -Encoding ASCII
    Write-Host 'qt.conf written: Prefix=. Plugins=.'
} elseif ((Get-Content $qtConf -Raw) -notmatch '(?m)^Prefix=\.\s*$') {
    Write-Host "qt.conf REPAIR: non-relative Prefix replaced:`n$(Get-Content $qtConf -Raw)"
    Set-Content -Path $qtConf -Value $qtConfBody -Encoding ASCII
}
# qoffscreen is needed for the headless GUI smoke below; windeployqt does
# not always deploy it.
$qoff = Join-Path $pkg 'platforms\qoffscreen.dll'
if (-not (Test-Path $qoff)) {
    $src = Find-Dll 'qoffscreen.dll'
    if ($src -and (Test-Path $src)) {
        Copy-Item $src $qoff -Force
        Write-Host 'platforms\qoffscreen.dll copied from QT_PATH for headless smoke'
    }
}

# --- 4. required paths ------------------------------------------------------
$required = @(
    'Opentoonz.exe',
    'Qt5Core.dll', 'Qt5Gui.dll', 'Qt5Widgets.dll',
    'platforms\qwindows.dll',
    'portablestuff\config',
    'portablestuff\profiles',
    'portablestuff\library',
    'vc_redist.x64.exe'
)
$missing = @()
foreach ($rel in $required) {
    if (-not (Test-Path (Join-Path $pkg $rel))) { $missing += $rel }
}
if ($missing.Count -gt 0) {
    Write-Host "MISSING from package: $($missing -join ', ')"
    exit 1
}
Write-Host "Package contents OK: $($required.Count) required paths present."

# --- 5. recursive PE import scan + repair -----------------------------------
# NOTE: Get-PeImports must return a plain (unrolled) array and the caller
# wraps it in @(): "return ,$names" + "@(Get-PeImports)" nests the array,
# so every import arrived as ONE space-joined blob name that matched
# nothing -- the false MISSING list of run 51328087335.
# Run 51328087335 listed system/Qt DLLs as MISSING: resolution must not
# depend on SystemRoot being set, on DLLs sitting at the package root, or
# on QT_PATH reaching this step. Order: package (recursive index) ->
# known Windows system DLLs / API-sets (allowlist, never shipped) ->
# System32/SysWOW64 on disk -> Qt/build search roots (repair copy).
# Only non-system DLLs unresolved after all of that fail the job.
$winRoot = $env:SystemRoot
if (-not $winRoot) { $winRoot = $env:WINDIR }
if (-not $winRoot) { $winRoot = 'C:\Windows' }
$systemDirs = @("$winRoot\System32", "$winRoot\SysWOW64", $winRoot)
$systemDlls = @{}
foreach ($d in 'advapi32','bcrypt','cfgmgr32','combase','comctl32','comdlg32',
  'crypt32','d2d1','d3d11','d3d12','d3d9','dbghelp','dcomp','ddraw','dhcpcsvc',
  'dnsapi','dwmapi','dwrite','dxgi','dxva2','gdi32','gdiplus','glu32','hid',
  'imm32','iphlpapi','kernel32','kernelbase','mf','mfplat','mfreadwrite',
  'mmdevapi','msvcrt','netapi32','ntdll','ole32','oleaut32','opengl32',
  'powrprof','psapi','rpcrt4','secur32','setupapi','shell32','shlwapi',
  'ucrtbase','user32','userenv','uxtheme','version','winhttp','wininet',
  'winmm','winspool','wintrust','ws2_32','wtsapi32','xinput1_3','xinput1_4') {
    $systemDlls["$d.dll"] = $true
}
function Test-SystemDll([string]$Name) {
    $n = $Name.ToLower()
    if ($n -match '^(api-ms-win-|ext-ms-|ms-win-)') { return $true }
    if ($systemDlls.ContainsKey($n)) { return $true }
    foreach ($dir in $systemDirs) {
        if (Test-Path "$dir\$Name" -ErrorAction SilentlyContinue) { return $true }
    }
    return $false
}
$pkgIndex = @{}
foreach ($f in Get-ChildItem $pkg -Recurse -File -Filter '*.dll' `
        -ErrorAction SilentlyContinue) {
    $k = $f.Name.ToLower()
    if (-not $pkgIndex.ContainsKey($k)) { $pkgIndex[$k] = $f.FullName }
}
$queue = [System.Collections.Queue]::new()
$queue.Enqueue((Join-Path $pkg 'Opentoonz.exe'))
$queue.Enqueue((Join-Path $pkg 'platforms\qwindows.dll'))
$scanned = @{}
$unresolved = @()
while ($queue.Count -gt 0) {
    $bin = $queue.Dequeue()
    $key = $bin.ToLower()
    if ($scanned.ContainsKey($key)) { continue }
    $scanned[$key] = $true
    foreach ($imp in @(Get-PeImports $bin)) {
        if (-not $imp) { continue }
        $name = [System.IO.Path]::GetFileName($imp.Trim())
        if (-not $name) { continue }
        $k = $name.ToLower()
        if ($pkgIndex.ContainsKey($k)) { $queue.Enqueue($pkgIndex[$k]); continue }
        if (Test-SystemDll $name) { continue }
        $src = Find-Dll $name
        if ($src -and $repair) {
            $inPkg = Join-Path $pkg $name
            Copy-Item $src $inPkg -Force
            $pkgIndex[$k] = $inPkg
            Write-Host "DLL REPAIR: $name (imported by $([System.IO.Path]::GetFileName($bin))) copied from $src"
            $queue.Enqueue($inPkg)
        } else {
            $unresolved += "$name (imported by $([System.IO.Path]::GetFileName($bin)))"
        }
    }
}
Write-Host "Import scan: $($scanned.Count) binaries walked."
if ($unresolved.Count -gt 0) {
    Write-Host 'MISSING non-system DLLs (this is what 0xC0000135 means):'
    $unresolved | Sort-Object -Unique | ForEach-Object { Write-Host "  $_" }
    exit 1
}
Write-Host 'Import scan OK: imports resolve in package, Qt/build roots, or Windows system DLLs.'

# --- 6. smoke: pre-GUI checks, then GUI launch ------------------------------
$exe = Join-Path $pkg 'Opentoonz.exe'
$logDir = Join-Path ([System.IO.Path]::GetTempPath()) "opentoonz-smoke-$PID"
New-Item -ItemType Directory -Force $logDir | Out-Null

function Invoke-Captured([string]$Label, [string[]]$Arguments,
                         [hashtable]$Env, [int]$TimeoutSeconds,
                         [bool]$MustExit) {
    $out = Join-Path $logDir "$Label.out.log"
    $err = Join-Path $logDir "$Label.err.log"
    $saved = @{}
    foreach ($k in $Env.Keys) {
        $saved[$k] = [Environment]::GetEnvironmentVariable($k)
        [Environment]::SetEnvironmentVariable($k, $Env[$k])
    }
    try {
        $startArgs = @{
            FilePath = $exe; WorkingDirectory = $pkg; PassThru = $true
            NoNewWindow = $true; RedirectStandardOutput = $out
            RedirectStandardError = $err
        }
        if ($null -ne $Arguments -and @($Arguments).Count -gt 0) { $startArgs.ArgumentList = $Arguments }
        $proc = Start-Process @startArgs
    } finally {
        foreach ($k in $Env.Keys) {
            [Environment]::SetEnvironmentVariable($k, $saved[$k])
        }
    }
    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)
    while (-not $proc.HasExited -and (Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 500
        $proc.Refresh()
    }
    $alive = -not $proc.HasExited
    if ($alive -and $MustExit) {
        Write-Host "SMOKE FAIL [$Label]: still running after ${TimeoutSeconds}s (expected exit)"
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        $alive = $false
    } elseif ($alive) {
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        $proc.WaitForExit(5000) | Out-Null
    }
    $code = $null; $hex = 'n/a'
    if ($proc.HasExited) {
        try {
            $code = [long]$proc.ExitCode
            $unsigned = if ($code -lt 0) { $code + 4294967296L } else { $code }
            $hex = '0x{0:X8}' -f $unsigned
        } catch {
            $code = $null; $hex = 'unavailable'
            Write-Host "[$Label] ExitCode unavailable: $($_.Exception.Message)"
        }
    }
    Write-Host "[$Label] alive-after-${TimeoutSeconds}s=$alive exit=$code ($hex)"
    foreach ($f in $out, $err) {
        if ((Test-Path $f) -and (Get-Item $f).Length -gt 0) {
            Write-Host "--- $f (tail) ---"
            Get-Content $f -Tail 40 | ForEach-Object { Write-Host "  $_" }
        }
    }
    return @{ Alive = $alive; ExitCode = $code; Hex = $hex }
}

function Show-EventLog([datetime]$Since) {
    try {
        $events = Get-WinEvent -FilterHashtable @{
            LogName = 'Application'; StartTime = $Since
            Id = 1000, 1001, 1026
        } -ErrorAction Stop | Select-Object -First 5
        foreach ($e in $events) {
            Write-Host "EVENT $($e.TimeCreated) id=$($e.Id) $($e.ProviderName)"
            ($e.Message -split "`n" | Select-Object -First 12) |
                ForEach-Object { Write-Host "  $_" }
        }
    } catch {
        Write-Host "EVENT LOG: no Application error events since $Since ($($_.Exception.Message))"
    }
}

$baseEnv = @{
    QT_DEBUG_PLUGINS = '1'
    QT_LOGGING_RULES = 'qt.qpa.*=true'
    QT_ENABLE_HIGHDPI_SCALING = '0'
}
# Pre-GUI: main.cpp handles these before QApplication, so a failure here
# is DLL/static-init; success + GUI crash isolates platform/OpenGL/input.
foreach ($check in @(@('version', '--version'),
                     @('self-check-float', '--self-check-float'))) {
    $r = Invoke-Captured -Label $check[0] -Arguments @($check[1]) -Env $baseEnv -TimeoutSeconds 30 -MustExit $true
    if ($r.ExitCode -ne 0) {
        Write-Host "SMOKE FAIL: $($check[1]) exited $($r.ExitCode) ($($r.Hex)) before GUI"
        Show-EventLog (Get-Date).AddMinutes(-5)
        exit 1
    }
}
Write-Host 'Pre-GUI checks OK: exe loads, static init and float core pass.'

# GUI: CI runners are headless/no-GPU. offscreen+software GL first (real
# MainWindow construction, no DWM/Wintab/desktop-GL callback), then the
# real windows platform via ANGLE/WARP as fallback.
$attempts = @()
if (Test-Path (Join-Path $pkg 'platforms\qoffscreen.dll')) {
    $attempts += @{ Label = 'gui-offscreen'; Env = $baseEnv + @{
        QT_QPA_PLATFORM = 'offscreen'; QT_OPENGL = 'software' } }
}
$attempts += @{ Label = 'gui-windows'; Env = $baseEnv + @{
    QT_QPA_PLATFORM = 'windows'; QT_OPENGL = 'angle'
    QT_ANGLE_PLATFORM = 'warp' } }

$smokeStart = Get-Date
foreach ($a in $attempts) {
    $r = Invoke-Captured -Label $a.Label -Arguments @() -Env $a.Env -TimeoutSeconds $SmokeSeconds -MustExit $false
    if ($r.Alive) {
        Write-Host "SMOKE OK [$($a.Label)]: alive after $SmokeSeconds s"
        exit 0
    }
    if ($r.Hex -eq '0xC0000135') {
        Write-Host 'STATUS_DLL_NOT_FOUND: delay-loaded/plugin DLL missing; see QT_DEBUG_PLUGINS log above.'
    } elseif ($r.Hex -eq '0xC000041D') {
        Write-Host 'STATUS_FATAL_USER_CALLBACK_EXCEPTION: unhandled exception in a Qt platform/OpenGL/input callback (headless runner), DLLs already proven OK above.'
    }
}
Write-Host 'SMOKE FAIL: GUI exited early on every platform attempt'
Show-EventLog $smokeStart
exit 1
