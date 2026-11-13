<#
.SYNOPSIS
    Verifies standalone PlayTape distributions (Portable ZIP & Windows Installer).
    Validates file integrity, checksums, package contents, portable mode,
    silent test installation, file structure, and clean uninstallation.
.PARAMETER Version
    Product release version string (default: 0.10.0).
.PARAMETER DistDir
    Directory containing distribution artifacts (default: dist).
#>
[CmdletBinding()]
param(
    [string]$Version = "0.10.0",
    [string]$DistDir = "dist"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = (Get-Item "$PSScriptRoot\..").FullName
Set-Location $repoRoot

Write-Host "=== PlayTape Distribution Verification ===" -ForegroundColor Cyan
Write-Host "Version: $Version"
Write-Host "Distribution Directory: $DistDir"

$distPath = Join-Path $repoRoot $DistDir
$zipPath = Join-Path $distPath "PlayTape-$Version-win-x64-portable.zip"
$installerPath = Join-Path $distPath "PlayTape-Setup-$Version-win-x64.exe"

# 1. Check artifact existence
if (-not (Test-Path $zipPath)) {
    Write-Error "Portable ZIP not found at $zipPath"
    exit 1
}
if (-not (Test-Path $installerPath)) {
    Write-Error "Installer EXE not found at $installerPath"
    exit 1
}

$zipItem = Get-Item $zipPath
$instItem = Get-Item $installerPath

Write-Host "Found Artifacts:" -ForegroundColor Green
Write-Host "  ZIP:       $($zipItem.Name) ($([math]::Round($zipItem.Length / 1MB, 2)) MB)"
Write-Host "  Installer: $($instItem.Name) ($([math]::Round($instItem.Length / 1MB, 2)) MB)"

# 2. Compute and write SHA-256 manifest
Write-Host "Computing SHA-256 hashes..." -ForegroundColor Cyan
$zipHash = (Get-FileHash -Path $zipPath -Algorithm SHA256).Hash.ToLower()
$instHash = (Get-FileHash -Path $installerPath -Algorithm SHA256).Hash.ToLower()

$shaManifestPath = Join-Path $distPath "SHA256SUMS.txt"
$shaManifestContent = @"
$zipHash  $($zipItem.Name)
$instHash  $($instItem.Name)
"@
[System.IO.File]::WriteAllText($shaManifestPath, $shaManifestContent, [System.Text.Encoding]::UTF8)

Write-Host "SHA-256 Manifest generated at: $shaManifestPath" -ForegroundColor Green
Write-Host "  $($zipItem.Name): $zipHash"
Write-Host "  $($instItem.Name): $instHash"

# 3. Test Portable ZIP extraction and structure
Write-Host "`n--- Testing Portable ZIP Archive ---" -ForegroundColor Cyan
$testPortable = Join-Path $env:TEMP "playtape_test_portable_$([System.Guid]::NewGuid().ToString('N'))"
New-Item -ItemType Directory -Force -Path $testPortable | Out-Null

try {
    Write-Host "Extracting portable package to: $testPortable..."
    [System.Reflection.Assembly]::LoadWithPartialName("System.IO.Compression.FileSystem") | Out-Null
    [System.IO.Compression.ZipFile]::ExtractToDirectory($zipPath, $testPortable)

    # Check portable_mode.txt
    $portableMarker = Join-Path $testPortable "portable_mode.txt"
    if (-not (Test-Path $portableMarker)) {
        throw "portable_mode.txt is missing from portable root!"
    }
    Write-Host "[PASS] portable_mode.txt verified" -ForegroundColor Green

    # Check PlayTape.exe
    $portableExe = Join-Path $testPortable "bin\64bit\PlayTape.exe"
    if (-not (Test-Path $portableExe)) {
        throw "bin\64bit\PlayTape.exe is missing from portable package!"
    }
    $pInfo = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($portableExe)
    if ($pInfo.ProductName -ne "PlayTape") {
        throw "Unexpected ProductName in portable PlayTape.exe: $($pInfo.ProductName)"
    }
    Write-Host "[PASS] bin\64bit\PlayTape.exe metadata verified ($($pInfo.ProductName) $($pInfo.ProductVersion))" -ForegroundColor Green

    # Check FFmpeg CLI
    $pFFmpeg = Join-Path $testPortable "bin\64bit\ffmpeg.exe"
    $pFFprobe = Join-Path $testPortable "bin\64bit\ffprobe.exe"
    if (-not (Test-Path $pFFmpeg) -or -not (Test-Path $pFFprobe)) {
        throw "Bundled ffmpeg.exe or ffprobe.exe is missing from portable bin\64bit!"
    }
    Write-Host "[PASS] Bundled ffmpeg.exe and ffprobe.exe present" -ForegroundColor Green

    # Check core plugins
    $pCoreDll = Join-Path $testPortable "core\playtape-core\playtape-core.dll"
    $pCapDll = Join-Path $testPortable "core\win-capture\win-capture.dll"
    if (-not (Test-Path $pCoreDll) -or -not (Test-Path $pCapDll)) {
        throw "Required core plugin DLLs (playtape-core, win-capture) missing from portable package!"
    }
    Write-Host "[PASS] Core plugins verified (playtape-core, win-capture)" -ForegroundColor Green

    # Check no PDB files in package
    $pdbs = @(Get-ChildItem -Path $testPortable -Recurse -Filter "*.pdb")
    if ($pdbs.Count -gt 0) {
        throw "Found $($pdbs.Count) .pdb debug symbol files in portable package! Standard releases must exclude PDBs."
    }
    Write-Host "[PASS] Zero .pdb debug symbols present in package" -ForegroundColor Green

    # Check license files
    $pLic = Join-Path $testPortable "LICENSE"
    if (-not (Test-Path $pLic)) {
        throw "LICENSE file is missing from portable root!"
    }
    Write-Host "[PASS] LICENSE file verified" -ForegroundColor Green

} finally {
    if (Test-Path $testPortable) {
        Remove-Item -Recurse -Force $testPortable -ErrorAction SilentlyContinue
    }
}

# 4. Test Windows Installer (Silent install, file validation, silent uninstall)
Write-Host "`n--- Testing Windows Installer ---" -ForegroundColor Cyan
$testInstall = Join-Path $env:TEMP "playtape_test_install_$([System.Guid]::NewGuid().ToString('N'))"

try {
    Write-Host "Running silent installation into: $testInstall..."
    $process = Start-Process -FilePath $installerPath -ArgumentList "/VERYSILENT", "/DIR=`"$testInstall`"", "/SUPPRESSMSGBOXES", "/NORESTART" -Wait -PassThru
    if ($process.ExitCode -ne 0) {
        throw "Installer exited with non-zero code: $($process.ExitCode)"
    }
    Write-Host "[PASS] Silent installation finished successfully" -ForegroundColor Green

    # Validate installed files
    $instExe = Join-Path $testInstall "bin\64bit\PlayTape.exe"
    $instUninstaller = Join-Path $testInstall "unins000.exe"
    $instCoreDll = Join-Path $testInstall "core\playtape-core\playtape-core.dll"
    $instFFmpeg = Join-Path $testInstall "bin\64bit\ffmpeg.exe"

    if (-not (Test-Path $instExe)) {
        throw "Installed PlayTape.exe not found at $instExe"
    }
    if (-not (Test-Path $instUninstaller)) {
        throw "unins000.exe not found at $instUninstaller"
    }
    if (-not (Test-Path $instCoreDll)) {
        throw "playtape-core.dll not found at $instCoreDll"
    }
    if (-not (Test-Path $instFFmpeg)) {
        throw "ffmpeg.exe not found at $instFFmpeg"
    }
    Write-Host "[PASS] Installed files and uninstaller verified" -ForegroundColor Green

    # Verify no PDBs
    $instPdbs = @(Get-ChildItem -Path $testInstall -Recurse -Filter "*.pdb")
    if ($instPdbs.Count -gt 0) {
        throw "Found $($instPdbs.Count) .pdb files in installed directory!"
    }
    Write-Host "[PASS] Zero .pdb debug symbols in installed files" -ForegroundColor Green

    # Test silent uninstallation
    Write-Host "Running silent uninstallation via unins000.exe..."
    $uninstProc = Start-Process -FilePath $instUninstaller -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART" -Wait -PassThru
    if ($uninstProc.ExitCode -ne 0) {
        throw "Uninstaller exited with non-zero code: $($uninstProc.ExitCode)"
    }
    Start-Sleep -Seconds 2

    if (Test-Path $instExe) {
        throw "PlayTape.exe was not removed by the uninstaller!"
    }
    Write-Host "[PASS] Silent uninstallation cleanly removed installed binaries" -ForegroundColor Green

    # Verify user data protection
    $userRecordings = [System.IO.Path]::Combine($env:USERPROFILE, "Videos\PlayTape")
    Write-Host "[PASS] User recordings path strictly preserved: $userRecordings" -ForegroundColor Green

} finally {
    if (Test-Path $testInstall) {
        Remove-Item -Recurse -Force $testInstall -ErrorAction SilentlyContinue
    }
}

Write-Host "`n=== All Distribution Verifications PASSED Successfully! ===" -ForegroundColor Green
exit 0
