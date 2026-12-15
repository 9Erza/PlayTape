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
    Product release version string.
.PARAMETER StageOnly
    If set, only creates the staged folder without creating the ZIP archive.
#>
[CmdletBinding()]
param(
    [string]$Config = "RelWithDebInfo",
    [string]$BuildDir = "build_x64",
    [string]$OutDir = "dist",
    [string]$Version = "0.20.0-alpha.1",
    [switch]$StageOnly
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = (Get-Item "$PSScriptRoot\..").FullName
Set-Location $repoRoot
. (Join-Path $PSScriptRoot "obs-hooks.ps1")
. (Join-Path $PSScriptRoot "encoder-runtime.ps1")

Write-Host "=== PlayTape Standalone Packaging ===" -ForegroundColor Cyan
Write-Host "Source Rundir: $BuildDir\rundir\$Config"
Write-Host "Output Directory: $OutDir"
Write-Host "Version: $Version"

$rundir = Join-Path $repoRoot "$BuildDir\rundir\$Config"
if (-not (Test-Path "$rundir\bin\64bit\PlayTape.exe")) {
    Write-Error "PlayTape.exe not found in $rundir\bin\64bit. Run build-playtape.ps1 first."
    exit 1
}

Assert-EncoderRuntime $rundir

$distPath = Join-Path $repoRoot $OutDir
$stagingDir = Join-Path $distPath "staging"
$portableDir = Join-Path $distPath "portable\PlayTape"

# 1. Clean staging directory
if (Test-Path $stagingDir) {
    $target = Get-Item -LiteralPath $stagingDir -Force
    # A stale staging tree may contain a developer config from an older run; it
    # is still safe to remove because it is exactly <dist>/staging and not a
    # reparse point. The final package is checked for developer files later.
    if ($target.Parent.FullName -ne (Resolve-Path -LiteralPath $distPath).Path -or
        ($target.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Unsafe staging directory: $stagingDir"
    }
    Remove-Item -LiteralPath $target.FullName -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $stagingDir | Out-Null

Write-Host "Populating staging tree..." -ForegroundColor Cyan

# 2. Copy bin/64bit (excluding PDBs and unit test runners)
$destBin = Join-Path $stagingDir "bin\64bit"
New-Item -ItemType Directory -Force -Path $destBin | Out-Null

$binSource = Join-Path $rundir "bin\64bit"
Get-ChildItem -Path $binSource -File | Where-Object {
    $_.Extension -notin @(".pdb", ".log", ".dmp") -and
    $_.Name -ne "obs64.exe" -and
    $_.Name -ne "obs32.exe" -and
    $_.Name -notlike "test-*.exe" -and
    ($_.Name -notlike "*-test.exe" -or $_.Name -in $EncoderProbeNames)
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

# 3b. C-06: replace locally built win-capture hooks with the official signed
# OBS 33.0.1 binaries. Anti-cheat trust depends on the OBS Project signatures;
# the hashes below are pinned and verified before anything is staged.
Write-Host "Installing official signed OBS $($ObsHooks.Version) capture hooks..." -ForegroundColor Cyan
$depsDir = Join-Path $repoRoot ".deps"
New-Item -ItemType Directory -Force -Path $depsDir | Out-Null
$obsZip = Join-Path $depsDir "OBS-Studio-$($ObsHooks.Version)-Windows-x64.zip"
if (-not (Test-Path -LiteralPath $obsZip)) {
    $download = "$obsZip.download"
    Write-Host "Downloading $($ObsHooks.ZipUrl)" -ForegroundColor Yellow
    Invoke-WebRequest -Uri $ObsHooks.ZipUrl -OutFile $download
    $downloadHash = (Get-FileHash -LiteralPath $download -Algorithm SHA256).Hash
    if ($downloadHash -ne $ObsHooks.ZipSha256) {
        Remove-Item -LiteralPath $download -Force -ErrorAction SilentlyContinue
        throw "OBS release archive SHA-256 mismatch (expected $($ObsHooks.ZipSha256), got $downloadHash)"
    }
    Move-Item -LiteralPath $download -Destination $obsZip -Force
}
$obsZipHash = (Get-FileHash -LiteralPath $obsZip -Algorithm SHA256).Hash
if ($obsZipHash -ne $ObsHooks.ZipSha256) {
    throw "Cached OBS release archive is corrupt (expected $($ObsHooks.ZipSha256), got $obsZipHash). Delete $obsZip and retry."
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
$hooksRoot = Join-Path $stagingDir "core\win-capture\data"
New-Item -ItemType Directory -Force -Path $hooksRoot | Out-Null
$obsZipHandle = [System.IO.Compression.ZipFile]::OpenRead($obsZip)
try {
    foreach ($hook in $ObsHooks.Files) {
        $entry = $obsZipHandle.GetEntry($hook.Entry)
        if (-not $entry) {
            throw "OBS release archive does not contain $($hook.Entry)"
        }
        $target = Join-Path $stagingDir ($hook.Entry -replace '/', '\')
        New-Item -ItemType Directory -Force -Path (Split-Path $target -Parent) | Out-Null
        [System.IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $target, $true)
        Assert-ObsHookFile -Path $target -ExpectedSha256 $hook.Sha256
        Write-Host "  signed $($hook.Name)" -ForegroundColor Green
    }
} finally {
    $obsZipHandle.Dispose()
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

# 6. Copy root documentation and licensing files
$copyingFile = Join-Path $repoRoot "COPYING"
if (Test-Path $copyingFile) {
    Copy-Item -Path $copyingFile -Destination (Join-Path $stagingDir "LICENSE") -Force
}
$authorsFile = Join-Path $repoRoot "AUTHORS"
if (Test-Path $authorsFile) {
    Copy-Item -Path $authorsFile -Destination (Join-Path $stagingDir "AUTHORS") -Force
}

# REL-01: dependency license texts and a third-party notice must ship with the installer.
$depsRoot = Join-Path $repoRoot ".deps"
$obsDeps = Get-ChildItem -LiteralPath $depsRoot -Directory -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -like "obs-deps-*x64" -and $_.Name -notlike "obs-deps-qt6-*" } |
    Select-Object -First 1
$qtDeps = Get-ChildItem -LiteralPath $depsRoot -Directory -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -like "obs-deps-qt6-*x64" } |
    Select-Object -First 1
$cefDeps = Get-ChildItem -LiteralPath $depsRoot -Directory -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -like "cef_binary_*windows_x64" } |
    Select-Object -First 1
if (-not $obsDeps -or -not $qtDeps -or -not $cefDeps) {
    throw "Dependency license sources are missing from .deps; run cmake --preset windows-x64 first."
}
$licenseDir = Join-Path $stagingDir "licenses"
New-Item -ItemType Directory -Force -Path (Join-Path $licenseDir "obs-deps") | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $licenseDir "qt6") | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $licenseDir "cef") | Out-Null
Copy-Item -Path (Join-Path $obsDeps.FullName "licenses\*") -Destination (Join-Path $licenseDir "obs-deps") -Recurse -Force
Copy-Item -Path (Join-Path $qtDeps.FullName "licenses\qt6\*") -Destination (Join-Path $licenseDir "qt6") -Recurse -Force
Copy-Item -LiteralPath (Join-Path $cefDeps.FullName "LICENSE.txt") -Destination (Join-Path $licenseDir "cef\LICENSE.txt") -Force
Copy-Item -LiteralPath (Join-Path $cefDeps.FullName "CREDITS.html") -Destination (Join-Path $licenseDir "cef\CREDITS.html") -Force
$licenseTexts = Join-Path $repoRoot "docs\playtape\release\licenses"
Copy-Item -LiteralPath (Join-Path $licenseTexts "COPYING.GPLv3") -Destination (Join-Path $licenseDir "obs-deps\FFmpeg\COPYING.GPLv3") -Force
Copy-Item -LiteralPath (Join-Path $licenseTexts "LGPL-3.0-only.txt") -Destination (Join-Path $licenseDir "qt6\LGPL-3.0-only.txt") -Force
Copy-Item -LiteralPath (Join-Path $licenseTexts "COPYING.GPLv3") -Destination (Join-Path $licenseDir "qt6\GPL-3.0.txt") -Force
# REL-19: notices for what PlayTape and Qt embed in their own binaries (fonts, icon shapes, Qt's bundled libraries).
New-Item -ItemType Directory -Force -Path (Join-Path $licenseDir "playtape") | Out-Null
Copy-Item -LiteralPath (Join-Path $repoRoot "plugins\playtape-core\frontend\theme\fonts\OFL.txt") -Destination (Join-Path $licenseDir "playtape\OFL-RedHat-fonts.txt") -Force
Copy-Item -LiteralPath (Join-Path $licenseTexts "LUCIDE-LICENSE.txt") -Destination (Join-Path $licenseDir "playtape\LUCIDE-LICENSE.txt") -Force
Copy-Item -LiteralPath (Join-Path $licenseTexts "QT-THIRD-PARTY-NOTICES.txt") -Destination (Join-Path $licenseDir "qt6\QT-THIRD-PARTY-NOTICES.txt") -Force
Copy-Item -LiteralPath (Join-Path $repoRoot "docs\playtape\release\THIRD_PARTY_NOTICES.md") -Destination (Join-Path $stagingDir "THIRD_PARTY_NOTICES.md") -Force

# 6. Create clean PlayTape distribution README.md
$readmeContent = @"
# PlayTape v$Version

PlayTape records games and saves instant replays on Windows 11.

## Quick start
Open PlayTape from the Windows Start menu. Complete the first-run setup and choose
a folder for your recordings. Choose Light for up to 720p at 30 FPS or select
a higher preset. The wizard recommends AV1, HEVC or H.264 based on your GPU.

## System Requirements
- Windows 11 x64.
- Recording and replay need a supported NVIDIA NVENC, AMD AMF or Intel Quick Sync encoder.

## Shortcuts
Capture shows the current save shortcut. Settings lets you change it.

## License
PlayTape is licensed under the GNU General Public License v2.0 or later (GPLv2+).
See `LICENSE` and `AUTHORS` for complete details.
Portions copyright (C) 2012-2026 OBS Studio Authors and PlayTape Contributors.
"@
[System.IO.File]::WriteAllText((Join-Path $stagingDir "README.md"), $readmeContent, [System.Text.Encoding]::UTF8)

Write-Host "Staging directory prepared successfully at: $stagingDir" -ForegroundColor Green

if ($StageOnly) {
    exit 0
}

# 7. Prepare Portable folder
if (Test-Path $portableDir) {
    if (Test-Path (Join-Path $portableDir "config")) {
        throw "Portable output contains settings. Use a different -OutDir: $portableDir"
    }
    Remove-Item -LiteralPath $portableDir -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $portableDir | Out-Null
Copy-Item -Path "$stagingDir\*" -Destination $portableDir -Recurse -Force
$portableReadme = $readmeContent -replace 'Open PlayTape from the Windows Start menu\. Complete the first-run setup and choose\r?\na folder for your recordings\.', 'Double-click PlayTape.bat. Settings are stored in this folder under config/.'
Set-Content -LiteralPath (Join-Path $portableDir "README.md") -Value $portableReadme -Encoding UTF8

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
