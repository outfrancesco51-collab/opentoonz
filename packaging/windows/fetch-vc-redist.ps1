# Ensure vc_redist.x64.exe (Microsoft Visual C++ 2015-2022 x64 runtime)
# is present in the package folder.
#
# Why this exists: windeployqt does NOT copy vc_redist.x64.exe by default
# (that needs --compiler-runtime, and the custom Qt build may not bundle
# it), so the package never contained it and verify-package.ps1 failed
# with "MISSING from package: vc_redist.x64.exe" (Release Windows run
# 51296707718). Nothing else in the workflow fetched it either.
#
# Order of sources:
#   1. already in the package (validated by size)
#   2. a Visual Studio 2022 installation on the runner
#   3. the official Microsoft permalink https://aka.ms/vs/17/release/vc_redist.x64.exe
# Downloaded/copied files are accepted only with a valid Authenticode
# signature from Microsoft. Exit 1 on any failure: a package without the
# runtime produces an installer whose app may not open.
#
# Usage: fetch-vc-redist.ps1 -PackageDir artifact
param(
    [Parameter(Mandatory = $true)][string]$PackageDir
)
$ErrorActionPreference = 'Stop'
$dest = Join-Path $PackageDir 'vc_redist.x64.exe'
$minBytes = 5MB

function Test-VcRedist([string]$Path) {
    if (-not (Test-Path $Path)) { return $false }
    if ((Get-Item $Path).Length -lt $minBytes) { return $false }
    $sig = Get-AuthenticodeSignature -FilePath $Path
    if ($sig.Status -ne 'Valid') { return $false }
    if ($sig.SignerCertificate.Subject -notmatch 'Microsoft') { return $false }
    return $true
}

if (Test-VcRedist $dest) {
    Write-Host "vc_redist.x64.exe already present and Microsoft-signed: $dest"
    exit 0
}
if (Test-Path $dest) { Remove-Item $dest -Force }

# 1. Copy from a local Visual Studio 2022 install, if present.
$vsRoots = @(
    'C:\Program Files\Microsoft Visual Studio\2022\Enterprise',
    'C:\Program Files\Microsoft Visual Studio\2022\Professional',
    'C:\Program Files\Microsoft Visual Studio\2022\Community',
    'C:\Program Files\Microsoft Visual Studio\2022\BuildTools'
)
foreach ($root in $vsRoots) {
    $found = Get-ChildItem -Path (Join-Path $root 'VC\Redist\MSVC') `
        -Filter 'vc_redist.x64.exe' -Recurse -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($found -and (Test-VcRedist $found.FullName)) {
        Copy-Item $found.FullName $dest -Force
        Write-Host "vc_redist.x64.exe copied from Visual Studio: $($found.FullName)"
        exit 0
    }
}

# 2. Download the official Microsoft redistributable.
$url = 'https://aka.ms/vs/17/release/vc_redist.x64.exe'
$tmp = "$dest.download"
try {
    Write-Host "Downloading vc_redist.x64.exe from $url"
    Invoke-WebRequest -Uri $url -OutFile $tmp -UseBasicParsing
    if (-not (Test-VcRedist $tmp)) {
        throw 'downloaded vc_redist.x64.exe failed size/Authenticode (Microsoft) validation'
    }
    Move-Item $tmp $dest -Force
    Write-Host "vc_redist.x64.exe downloaded and Microsoft-signed: $dest ($((Get-Item $dest).Length) bytes)"
    exit 0
} catch {
    if (Test-Path $tmp) { Remove-Item $tmp -Force }
    Write-Host "ERROR: could not obtain vc_redist.x64.exe: $($_.Exception.Message)"
    exit 1
}
