# Verify a packaged OpenToonz folder can actually start.
# Usage: verify-package.ps1 -PackageDir artifact [-SmokeSeconds 20]
# Fails (exit 1) when a required runtime file is missing or the exe exits
# immediately during the smoke launch. Run in CI after packaging and after
# building the installer, so a green build proves the app opens.
param(
    [Parameter(Mandatory = $true)][string]$PackageDir,
    [int]$SmokeSeconds = 20
)
$ErrorActionPreference = 'Stop'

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
    if (-not (Test-Path (Join-Path $PackageDir $rel))) { $missing += $rel }
}
if ($missing.Count -gt 0) {
    Write-Host "MISSING from package: $($missing -join ', ')"
    exit 1
}
Write-Host "Package contents OK: $($required.Count) required paths present."

# Smoke launch: the app must still be alive after $SmokeSeconds (it shows a
# splash/main window; an instant exit means a missing DLL or stuff tree).
$exe = Join-Path (Resolve-Path $PackageDir) 'Opentoonz.exe'
$proc = Start-Process -FilePath $exe -WorkingDirectory (Resolve-Path $PackageDir) -PassThru
Start-Sleep -Seconds $SmokeSeconds
if ($proc.HasExited) {
    Write-Host "SMOKE FAIL: Opentoonz.exe exited early with code $($proc.ExitCode)"
    exit 1
}
Write-Host "SMOKE OK: Opentoonz.exe alive after $SmokeSeconds s (pid $($proc.Id))"
Stop-Process -Id $proc.Id -Force
exit 0
