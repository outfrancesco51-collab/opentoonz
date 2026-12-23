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
#   5. smoke-launches the exe and reports the exit code in hex.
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
            $span = [Math]::Max($vsize, $rawSize)
            if ($rva -ge $vaddr -and $rva -lt $vaddr + $span) {
                return [int]($rawPtr + ($rva - $vaddr))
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
$searchRoots = @()
if ($env:QT_PATH) { $searchRoots += (Join-Path $env:QT_PATH 'bin') }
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
if ($env:QT_PATH) {
    $deploy = Join-Path $env:QT_PATH 'bin\windeployqt.exe'
    if (Test-Path $deploy) {
        Write-Host "Running windeployqt: $deploy"
        & $deploy (Join-Path $pkg 'Opentoonz.exe') --opengl --compiler-runtime
        if ($LASTEXITCODE -ne 0) {
            Write-Host "windeployqt exited $LASTEXITCODE (continuing to import scan)"
        }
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
$system32 = Join-Path $env:SystemRoot 'System32'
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
    foreach ($imp in (Get-PeImports $bin)) {
        $name = [System.IO.Path]::GetFileName($imp)
        if ($name -match '^(api-ms-win-|ext-ms-)') { continue }
        $inPkg = Join-Path $pkg $name
        if (Test-Path $inPkg) { $queue.Enqueue($inPkg); continue }
        if (Test-Path (Join-Path $system32 $name)) { continue }
        $src = Find-Dll $name
        if ($src -and $repair) {
            Copy-Item $src $inPkg -Force
            Write-Host "DLL REPAIR: $name (imported by $([System.IO.Path]::GetFileName($bin))) copied from $src"
            $queue.Enqueue($inPkg)
        } else {
            $unresolved += "$name (imported by $([System.IO.Path]::GetFileName($bin)))"
        }
    }
}
Write-Host "Import scan: $($scanned.Count) binaries walked."
if ($unresolved.Count -gt 0) {
    Write-Host 'MISSING DLLs (this is what 0xC0000135 means):'
    $unresolved | Sort-Object -Unique | ForEach-Object { Write-Host "  $_" }
    exit 1
}
Write-Host 'Import scan OK: every imported DLL resolves in package or System32.'

# --- 6. smoke launch ---------------------------------------------------------
$exe = Join-Path $pkg 'Opentoonz.exe'
$proc = Start-Process -FilePath $exe -WorkingDirectory $pkg -PassThru
Start-Sleep -Seconds $SmokeSeconds
if ($proc.HasExited) {
    $hex = '0x{0:X8}' -f ($proc.ExitCode -band 0xFFFFFFFFL)
    Write-Host "SMOKE FAIL: Opentoonz.exe exited early, code $($proc.ExitCode) ($hex)"
    if ($hex -eq '0xC0000135') {
        Write-Host 'STATUS_DLL_NOT_FOUND: a delay-loaded or plugin DLL is still missing; see import scan above.'
    }
    exit 1
}
Write-Host "SMOKE OK: Opentoonz.exe alive after $SmokeSeconds s (pid $($proc.Id))"
Stop-Process -Id $proc.Id -Force
exit 0
