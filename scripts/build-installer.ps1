<#
.SYNOPSIS
    Compiles the PlayTape Windows installer executable using Inno Setup 6.
.PARAMETER Version
    Product release version string.
.PARAMETER StagingDir
    Directory containing staged standalone application files (default: staging under OutDir).
.PARAMETER OutDir
    Output directory for the compiled installer EXE (default: dist).
#>
[CmdletBinding()]
param(
    [string]$Version = "0.20.0-alpha.1",
    [string]$StagingDir,
    [string]$OutDir = "dist"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = (Get-Item "$PSScriptRoot\..").FullName
Set-Location $repoRoot
. (Join-Path $PSScriptRoot "encoder-runtime.ps1")

Write-Host "=== PlayTape Installer Compilation ===" -ForegroundColor Cyan
Write-Host "Repository: $repoRoot"
Write-Host "Version: $Version"

# 1. Locate Inno Setup 6 Compiler (ISCC.exe)
$isccCandidates = @(
    "C:\Program Files (x86)\Inno Setup 6\ISCC.exe",
    "C:\Program Files\Inno Setup 6\ISCC.exe",
    (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe"),
    (Get-Command iscc.exe -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source -ErrorAction SilentlyContinue)
)

$isccPath = $null
foreach ($cand in $isccCandidates) {
    if ($cand -and (Test-Path $cand)) {
        $isccPath = $cand
        break
    }
}

if (-not $isccPath) {
    Write-Error "Inno Setup 6 compiler (ISCC.exe) was not found. Please install Inno Setup 6."
    exit 1
}

Write-Host "Found Inno Setup Compiler: $isccPath" -ForegroundColor Green

# 2. Verify staging directory exists and is populated
if (-not $StagingDir) {
    $StagingDir = Join-Path $OutDir "staging"
}
$absStaging = if ([IO.Path]::IsPathRooted($StagingDir)) { $StagingDir } else { Join-Path $repoRoot $StagingDir }
if (-not (Test-Path "$absStaging\bin\64bit\PlayTape.exe")) {
    if ($StagingDir -ne (Join-Path $OutDir "staging")) {
        throw "Custom staging directory is incomplete: $absStaging"
    }
    Write-Host "Staging directory not found or incomplete. Generating staging files..." -ForegroundColor Yellow
    & "$PSScriptRoot\package-portable.ps1" -StageOnly -Version $Version -OutDir $OutDir
    if ($LASTEXITCODE -ne 0) {
        Write-Error "Failed to generate staging directory."
        exit $LASTEXITCODE
    }
}

$stagedExe = Join-Path $absStaging "bin\64bit\PlayTape.exe"
$stagedVersion = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($stagedExe).ProductVersion
if ($Version -ne $stagedVersion) {
    throw "Expected PlayTape $Version in staging, found $stagedVersion. Rebuild PlayTape and refresh staging."
}
foreach ($required in @("bin\64bit\ffmpeg.exe", "bin\64bit\ffprobe.exe",
                        "bin\64bit\libobs-d3d11.dll", "bin\64bit\libobs-winrt.dll",
                        "core\playtape-core\playtape-core.dll",
                        "core\win-capture\win-capture.dll")) {
    if (-not (Test-Path -LiteralPath (Join-Path $absStaging $required))) {
        throw "Installed package staging is missing a required file: $required"
    }
}
Assert-EncoderRuntime $absStaging
python -I (Join-Path $PSScriptRoot "check_injection.py") $absStaging
if ($LASTEXITCODE -ne 0) { throw "Installed package staging contains injection or hooking components." }
foreach ($developerItem in @("config", "portable_mode.txt", "PlayTape.bat")) {
    if (Test-Path -LiteralPath (Join-Path $absStaging $developerItem)) {
        throw "Installed package staging contains a portable item: $developerItem"
    }
}
$privateFiles = @(Get-ChildItem -LiteralPath $absStaging -Recurse -File |
    Where-Object { $_.Extension -in @(".log", ".dmp") })
if ($privateFiles.Count -gt 0) {
    throw "Installed package staging contains private files: $($privateFiles.Name -join ', ')"
}
$obsLaunchers = @(Get-ChildItem -LiteralPath $absStaging -Recurse -File |
    Where-Object { $_.Name -in @("obs64.exe", "obs32.exe") })
if ($obsLaunchers.Count -gt 0) {
    throw "Installed package staging contains an OBS launcher: $($obsLaunchers.FullName -join ', ')"
}

# 3. Compile Inno Setup Script
$issScript = Join-Path $repoRoot "installer\playtape_setup.iss"
if (-not (Test-Path $issScript)) {
    Write-Error "Inno Setup script not found at $issScript"
    exit 1
}
$issText = Get-Content -LiteralPath $issScript -Raw
if ($issText -match 'SteamPath|Counter-Strike Global Offensive|KEEPPLAYTAPEGSI|gamestate_integration') {
    throw "The installer must not touch Steam/CS2 directories or the GSI config (REL-12)."
}

Write-Host "Compiling installer using ISCC..." -ForegroundColor Cyan
$absOut = Join-Path $repoRoot $OutDir
& $isccPath "/Q" "/DStageDir=$absStaging" "/O$absOut" $issScript
if ($LASTEXITCODE -ne 0) {
    Write-Error "ISCC compilation failed with exit code $LASTEXITCODE"
    exit $LASTEXITCODE
}

$installerExe = Join-Path $repoRoot "$OutDir\PlayTape-Setup-$Version-win-x64.exe"
if (-not (Test-Path $installerExe)) {
    Write-Error "Compiled installer not found at $installerExe"
    exit 1
}

$instItem = Get-Item $installerExe
$instSizeMB = [math]::Round($instItem.Length / 1MB, 2)
$instVersion = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($installerExe)

Write-Host "Installer compiled successfully:" -ForegroundColor Green
Write-Host "  File:    $installerExe"
Write-Host "  Size:    $instSizeMB MB"
Write-Host "  Product: $($instVersion.ProductName)"
Write-Host "  Version: $($instVersion.ProductVersion)"

exit 0
