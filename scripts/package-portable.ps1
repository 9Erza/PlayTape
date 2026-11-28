<#
.SYNOPSIS
    Packages the standalone PlayTape distribution into portable directory and ZIP archive.
.PARAMETER Config
    CMake build configuration (default: RelWithDebInfo).
.PARAMETER BuildDir
    Build directory name (default: build_x64).
.PARAMETER OutDir
    Output directory for staged files and ZIP (default: dist).
.PARAMETER Version
    Product release version string (default: 0.11.0).
.PARAMETER StageOnly
    If set, only creates the staged folder without creating the ZIP archive.
#>
[CmdletBinding()]
param(
    [string]$Config = "RelWithDebInfo",
    [string]$BuildDir = "build_x64",
    [string]$OutDir = "dist",
    [string]$Version = "0.18.2",
    [switch]$StageOnly
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = (Get-Item "$PSScriptRoot\..").FullName
Set-Location $repoRoot

Write-Host "=== PlayTape Standalone Packaging ===" -ForegroundColor Cyan
Write-Host "Source Rundir: $BuildDir\rundir\$Config"
Write-Host "Output Directory: $OutDir"
Write-Host "Version: $Version"

$rundir = Join-Path $repoRoot "$BuildDir\rundir\$Config"
if (-not (Test-Path "$rundir\bin\64bit\PlayTape.exe")) {
    Write-Error "PlayTape.exe not found in $rundir\bin\64bit. Run build-playtape.ps1 first."
    exit 1
}

$distPath = Join-Path $repoRoot $OutDir
$stagingDir = Join-Path $distPath "staging"
$portableDir = Join-Path $distPath "portable\PlayTape"

# 1. Clean staging directory
if (Test-Path $stagingDir) {
    Remove-Item -Recurse -Force $stagingDir
}
New-Item -ItemType Directory -Force -Path $stagingDir | Out-Null

Write-Host "Populating staging tree..." -ForegroundColor Cyan

# 2. Copy bin/64bit (excluding PDBs and unit test runners)
$destBin = Join-Path $stagingDir "bin\64bit"
New-Item -ItemType Directory -Force -Path $destBin | Out-Null

$binSource = Join-Path $rundir "bin\64bit"
Get-ChildItem -Path $binSource -File | Where-Object {
    $_.Extension -ne ".pdb" -and
    $_.Name -notlike "test-*.exe" -and
    $_.Name -ne "obs-x264-test.exe"
} | ForEach-Object {
    Copy-Item -Path $_.FullName -Destination $destBin -Force
}

# Copy Qt plugin subdirectories from bin/64bit
$qtDirs = @("platforms", "styles", "imageformats", "iconengines", "multimedia", "tls")
foreach ($qDir in $qtDirs) {
    $srcSub = Join-Path $binSource $qDir
    if (Test-Path $srcSub) {
        $destSub = Join-Path $destBin $qDir
        Copy-Item -Path $srcSub -Destination $destSub -Recurse -Force
    }
}

# Copy FFmpeg and ffprobe standalone binaries from .deps into bin/64bit
$ffmpegSrc = Join-Path $repoRoot ".deps\obs-deps-2026-10-23-x64\bin\ffmpeg.exe"
$ffprobeSrc = Join-Path $repoRoot ".deps\obs-deps-2026-10-23-x64\bin\ffprobe.exe"

if (Test-Path $ffmpegSrc) {
    Copy-Item -Path $ffmpegSrc -Destination $destBin -Force
    Write-Host "Bundled FFmpeg CLI: ffmpeg.exe" -ForegroundColor Green
} else {
    Write-Warning "ffmpeg.exe not found at $ffmpegSrc"
}

if (Test-Path $ffprobeSrc) {
    Copy-Item -Path $ffprobeSrc -Destination $destBin -Force
    Write-Host "Bundled FFmpeg CLI: ffprobe.exe" -ForegroundColor Green
} else {
    Write-Warning "ffprobe.exe not found at $ffprobeSrc"
}

# 3. Copy core modules (excluding PDBs)
$destCore = Join-Path $stagingDir "core"
New-Item -ItemType Directory -Force -Path $destCore | Out-Null

$coreSource = Join-Path $rundir "core"
if (Test-Path $coreSource) {
    Get-ChildItem -Path $coreSource -Directory | ForEach-Object {
        $moduleName = $_.Name
        $targetModuleDir = Join-Path $destCore $moduleName
        New-Item -ItemType Directory -Force -Path $targetModuleDir | Out-Null

        Get-ChildItem -Path $_.FullName -File | Where-Object {
            $_.Extension -ne ".pdb"
        } | ForEach-Object {
            Copy-Item -Path $_.FullName -Destination $targetModuleDir -Force
        }

        # Subdirectories within module if any
        Get-ChildItem -Path $_.FullName -Directory | ForEach-Object {
            Copy-Item -Path $_.FullName -Destination $targetModuleDir -Recurse -Force
            # Clean any PDBs inside subdirs
            Get-ChildItem -Path (Join-Path $targetModuleDir $_.Name) -Recurse -Filter "*.pdb" -ErrorAction SilentlyContinue | Remove-Item -Force
        }
    }
}

# 4. Copy data directory (excluding test output and test data)
$destData = Join-Path $stagingDir "data"
New-Item -ItemType Directory -Force -Path $destData | Out-Null

$dataSource = Join-Path $rundir "data"
if (Test-Path $dataSource) {
    Get-ChildItem -Path $dataSource -Directory | Where-Object {
        $_.Name -notlike "*test*"
    } | ForEach-Object {
        Copy-Item -Path $_.FullName -Destination $destData -Recurse -Force
    }
}

# 5. Clean any lingering PDB debug symbol files anywhere in staging
Get-ChildItem -Path $stagingDir -Recurse -Filter "*.pdb" -ErrorAction SilentlyContinue | Remove-Item -Force

# 5b. Pre-seed PlayTape-Default profile and global config for guaranteed 1080p60 AV1
$sourceProf = Join-Path $rundir "config\obs-studio\basic\profiles\PlayTape-Default"
$destProf = Join-Path $stagingDir "config\obs-studio\basic\profiles\PlayTape-Default"
if (Test-Path $sourceProf) {
    New-Item -ItemType Directory -Force -Path $destProf | Out-Null
    Copy-Item -Path "$sourceProf\*" -Destination $destProf -Recurse -Force
}
$sourceGlobal = Join-Path $rundir "config\obs-studio\global.ini"
if (Test-Path $sourceGlobal) {
    $destGlobalDir = Join-Path $stagingDir "config\obs-studio"
    New-Item -ItemType Directory -Force -Path $destGlobalDir | Out-Null
    Copy-Item -Path $sourceGlobal -Destination $destGlobalDir -Force
}

# 6. Copy root documentation and licensing files
$copyingFile = Join-Path $repoRoot "COPYING"
if (Test-Path $copyingFile) {
    Copy-Item -Path $copyingFile -Destination (Join-Path $stagingDir "LICENSE") -Force
}
$authorsFile = Join-Path $repoRoot "AUTHORS"
if (Test-Path $authorsFile) {
    Copy-Item -Path $authorsFile -Destination (Join-Path $stagingDir "AUTHORS") -Force
}

# 6. Create clean PlayTape distribution README.md
$readmeContent = @"
# PlayTape v$Version-m3f

PlayTape is a native high-performance Windows game clip & replay studio built upon OBS Studio 33.0.1 and libobs.

## Quick Start (Portable Mode)
- Double-click `PlayTape.bat` in this folder, or run `bin\64bit\PlayTape.exe --portable`.
- All configuration is saved locally in the `config/PlayTape/` subfolder.
- The portable version does NOT write to the Windows Registry and does NOT interfere with existing OBS Studio installations.

## System Requirements
- Windows 10 (1903+) or Windows 11 64-bit
- Modern GPU with hardware encoding support:
  - AMD Radeon RX 5000+ (RDNA/RDNA2/RDNA3) for AV1 / HEVC / AVC
  - NVIDIA GeForce GTX 16-series / RTX 20/30/40/50-series for NVENC AV1 / HEVC / NVENC H.264
  - Intel Arc / Iris Xe for QSV AV1 / HEVC / AVC

## Default Hotkeys
- **F10**: Save Replay buffer clip
- **F9**: Toggle Replay buffer recording
- **F8**: Open Clip Editor
- **F7**: Open Clips Library

## License
PlayTape is licensed under the GNU General Public License v2.0 or later (GPLv2+).
See `LICENSE` and `AUTHORS` for complete details.
Portions copyright (C) 2012-2026 OBS Studio Authors and PlayTape Contributors.
"@
[System.IO.File]::WriteAllText((Join-Path $stagingDir "README.md"), $readmeContent, [System.Text.Encoding]::UTF8)

Write-Host "Staging directory prepared successfully at: $stagingDir" -ForegroundColor Green

# 7. Prepare Portable folder
if (Test-Path $portableDir) {
    Remove-Item -Recurse -Force $portableDir
}
New-Item -ItemType Directory -Force -Path $portableDir | Out-Null
Copy-Item -Path "$stagingDir\*" -Destination $portableDir -Recurse -Force

# Mark portable mode
Set-Content -Path (Join-Path $portableDir "portable_mode.txt") -Value "PlayTape Portable Mode" -Encoding ASCII

# Add convenient root batch launcher for portable
$launcherBat = @"
@echo off
cd /d "%~dp0bin\64bit"
start "" PlayTape.exe --portable %*
"@
[System.IO.File]::WriteAllText((Join-Path $portableDir "PlayTape.bat"), $launcherBat, [System.Text.Encoding]::ASCII)

Write-Host "Portable directory populated at: $portableDir" -ForegroundColor Green

if ($StageOnly) {
    Write-Host "StageOnly specified. Skipping ZIP archive creation." -ForegroundColor Yellow
    exit 0
}

# 8. Create Portable ZIP archive
$zipName = "PlayTape-$Version-win-x64-portable.zip"
$zipPath = Join-Path $distPath $zipName
if (Test-Path $zipPath) {
    Remove-Item -Force $zipPath
}

Write-Host "Creating ZIP archive: $zipPath..." -ForegroundColor Cyan
[System.Reflection.Assembly]::LoadWithPartialName("System.IO.Compression.FileSystem") | Out-Null
[System.IO.Compression.ZipFile]::CreateFromDirectory($portableDir, $zipPath, [System.IO.Compression.CompressionLevel]::Optimal, $false)

$zipItem = Get-Item $zipPath
$zipSizeMB = [math]::Round($zipItem.Length / 1MB, 2)
Write-Host "Portable ZIP created successfully: $zipPath ($zipSizeMB MB)" -ForegroundColor Green

exit 0
