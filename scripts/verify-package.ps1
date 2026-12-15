<#
.SYNOPSIS
    Verifies standalone PlayTape distributions (Portable ZIP & Windows Installer).
    Validates file integrity, checksums, package contents, portable mode,
    silent test installation, file structure, and clean uninstallation.
.PARAMETER Version
    Product release version string.
.PARAMETER DistDir
    Directory containing distribution artifacts (default: dist).
.PARAMETER InstallerOnly
    Verify the installed distribution without requiring a developer portable ZIP.
.PARAMETER NoInstall
    Static verification of the installer and staging tree without running the installer
    without changing the installed state. The full verification checks for an existing PlayTape installation.
#>
[CmdletBinding()]
param(
    [string]$Version = "0.20.0-alpha.1",
    [string]$DistDir = "dist",
    [switch]$InstallerOnly,
    [switch]$NoInstall
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function Get-PackagedTestExecutables([string]$Root) {
    $probePaths = @($EncoderProbeNames | ForEach-Object { Join-Path $Root "bin\64bit\$_" })
    Get-ChildItem -LiteralPath $Root -Recurse -File | Where-Object {
        ($_.Name -like "test-*.exe" -or $_.Name -like "*-test.exe") -and
        $_.FullName -notin $probePaths
    }
}

function Remove-TestDirectory([string]$Path) {
    if (Test-Path -LiteralPath $Path) {
        $target = Get-Item -LiteralPath $Path -Force
        $temp = (Resolve-Path -LiteralPath $env:TEMP).Path
        if ($target.Parent.FullName -ne $temp -or
            $target.Name -notmatch '^playtape_test_(install|portable)_[0-9a-f]{32}$' -or
            ($target.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "Unexpected package verification directory: $Path"
        }
        Remove-Item -LiteralPath $target.FullName -Recurse -Force
    }
}

$repoRoot = (Get-Item "$PSScriptRoot\..").FullName
Set-Location $repoRoot
. (Join-Path $PSScriptRoot "obs-hooks.ps1")
. (Join-Path $PSScriptRoot "encoder-runtime.ps1")

Write-Host "=== PlayTape Distribution Verification ===" -ForegroundColor Cyan
Write-Host "Version: $Version"
Write-Host "Distribution Directory: $DistDir"

$distPath = if ([IO.Path]::IsPathRooted($DistDir)) { $DistDir } else { Join-Path $repoRoot $DistDir }
$zipPath = Join-Path $distPath "PlayTape-$Version-win-x64-portable.zip"
$installerPath = Join-Path $distPath "PlayTape-Setup-$Version-win-x64.exe"
$requiredNotices = @("licenses\obs-deps\FFmpeg\COPYING.GPLv3",
    "licenses\qt6\LGPL-3.0-only.txt", "licenses\qt6\GPL-3.0.txt",
    "licenses\cef\LICENSE.txt", "licenses\cef\CREDITS.html",
    "licenses\playtape\OFL-RedHat-fonts.txt", "licenses\playtape\LUCIDE-LICENSE.txt",
    "licenses\qt6\QT-THIRD-PARTY-NOTICES.txt")

# 1. Check artifact existence
if (-not $InstallerOnly -and -not (Test-Path $zipPath)) {
    Write-Error "Portable ZIP not found at $zipPath"
    exit 1
}
if (-not (Test-Path $installerPath)) {
    Write-Error "Installer EXE not found at $installerPath"
    exit 1
}

$instItem = Get-Item $installerPath

Write-Host "Found Artifacts:" -ForegroundColor Green
if (-not $InstallerOnly) {
    $zipItem = Get-Item $zipPath
    Write-Host "  ZIP:       $($zipItem.Name) ($([math]::Round($zipItem.Length / 1MB, 2)) MB)"
}
Write-Host "  Installer: $($instItem.Name) ($([math]::Round($instItem.Length / 1MB, 2)) MB)"

# 2. Compute and write SHA-256 manifest
Write-Host "Computing SHA-256 hashes..." -ForegroundColor Cyan
$instHash = (Get-FileHash -Path $installerPath -Algorithm SHA256).Hash.ToLower()

$shaManifestPath = Join-Path $distPath "SHA256SUMS-$Version-packages.txt"
$shaManifestContent = if (-not $InstallerOnly) {
    $zipHash = (Get-FileHash -Path $zipPath -Algorithm SHA256).Hash.ToLower()
    "$zipHash  $($zipItem.Name)`n$instHash  $($instItem.Name)"
} else {
    "$instHash  $($instItem.Name)"
}
[System.IO.File]::WriteAllText($shaManifestPath, $shaManifestContent, [System.Text.Encoding]::UTF8)

Write-Host "SHA-256 Manifest generated at: $shaManifestPath" -ForegroundColor Green
if (-not $InstallerOnly) { Write-Host "  $($zipItem.Name): $zipHash" }
Write-Host "  $($instItem.Name): $instHash"

$instInfo = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($installerPath)
if (([string]$instInfo.ProductName).Trim() -ne "PlayTape" -or
    ([string]$instInfo.ProductVersion).Trim() -ne $Version) {
    throw "Unexpected installer metadata: $($instInfo.ProductName) $($instInfo.ProductVersion)"
}
Write-Host "[PASS] Installer metadata: PlayTape $($instInfo.ProductVersion)" -ForegroundColor Green

if ($NoInstall) {
    Write-Host "`n--- Static staging and installer verification (no install) ---" -ForegroundColor Cyan
    $stage = Join-Path $distPath "staging"
    if (-not (Test-Path -LiteralPath (Join-Path $stage "bin\64bit\PlayTape.exe"))) {
        throw "Static verification needs the installer staging tree at $stage."
    }
    $stageExe = Join-Path $stage "bin\64bit\PlayTape.exe"
    $stageInfo = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($stageExe)
    if (([string]$stageInfo.ProductName).Trim() -ne "PlayTape" -or
        ([string]$stageInfo.ProductVersion).Trim() -ne $Version) {
        throw "Unexpected staged PlayTape.exe metadata: $($stageInfo.ProductName) $($stageInfo.ProductVersion)"
    }
    foreach ($required in @("bin\64bit\ffmpeg.exe", "bin\64bit\ffprobe.exe",
                            "bin\64bit\libobs-d3d11.dll", "bin\64bit\libobs-winrt.dll",
                            "bin\64bit\Qt6Multimedia.dll", "bin\64bit\Qt6MultimediaWidgets.dll",
                            "bin\64bit\tls\qschannelbackend.dll",
                            "core\playtape-core\playtape-core.dll",
                            "core\win-capture\win-capture.dll",
                            "LICENSE", "AUTHORS", "THIRD_PARTY_NOTICES.md",
                            "licenses\obs-deps", "licenses\qt6") + $requiredNotices) {
        if (-not (Test-Path -LiteralPath (Join-Path $stage $required))) {
            throw "Staging is missing a required file: $required"
        }
    }
    foreach ($developerItem in @("config", "portable_mode.txt", "PlayTape.bat")) {
        if (Test-Path -LiteralPath (Join-Path $stage $developerItem)) {
            throw "Staging contains a portable item: $developerItem"
        }
    }
    $hookRoot = Join-Path $stage "core\win-capture\data"
    foreach ($hook in $ObsHooks.Files) {
        Assert-ObsHookFile -Path (Join-Path $hookRoot $hook.Name) -ExpectedSha256 $hook.Sha256
    }
    Assert-EncoderRuntime $stage
    $forbidden = @(Get-ChildItem -LiteralPath $stage -Recurse -File | Where-Object {
        $_.Name -in @("obs64.exe", "obs32.exe") -or
        $_.Extension -in @(".pdb", ".log", ".dmp")
    })
    $forbidden += @(Get-PackagedTestExecutables $stage)
    if ($forbidden.Count -gt 0) {
        throw "Staging contains forbidden files: $($forbidden.FullName -join ', ')"
    }
    $iss = Get-Content -LiteralPath (Join-Path $repoRoot "installer\playtape_setup.iss") -Raw
    if ($iss -notmatch 'Filename: "\{app\}\\bin\\64bit\\\{#MyAppExeName\}"' -or
        $iss -notmatch 'WorkingDir: "\{app\}\\bin\\64bit"') {
        throw "The installer shortcuts must launch bin\64bit\PlayTape.exe from its working directory."
    }
    Write-Host "[PASS] Staging contents, hooks, licenses and shortcut paths verified (no install)" -ForegroundColor Green
    Write-Host "`n=== Static distribution verification PASSED (installer was not run) ===" -ForegroundColor Green
    exit 0
}

# The installer uses the production AppId. Protect any existing install entry.
$uninstallKey = '{8B5C9F1A-3E2D-4C5A-9D7E-8F1A2B3C4D5E}_is1'
foreach ($hive in @('HKCU:\', 'HKLM:\')) {
    foreach ($key in @('SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall',
                       'SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall')) {
        if (Test-Path (Join-Path $hive "$key\$uninstallKey")) {
            throw "PlayTape is already installed. Use -NoInstall to verify its files without changing the existing installation."
        }
    }
}

# 3. Test Portable ZIP extraction and structure (developer packages)
if (-not $InstallerOnly) {
    Write-Host "`n--- Testing Portable ZIP Archive ---" -ForegroundColor Cyan
    $testPortable = Join-Path $env:TEMP "playtape_test_portable_$([System.Guid]::NewGuid().ToString('N'))"
    New-Item -ItemType Directory -Force -Path $testPortable | Out-Null

    try {
        Write-Host "Extracting portable package to: $testPortable..."
        [System.Reflection.Assembly]::LoadWithPartialName("System.IO.Compression.FileSystem") | Out-Null
        [System.IO.Compression.ZipFile]::ExtractToDirectory($zipPath, $testPortable)

        if (Test-Path (Join-Path $testPortable "config")) {
            throw "The portable package contains developer-run configuration files."
        }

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
        if ($pInfo.ProductName -ne "PlayTape" -or $pInfo.ProductVersion -ne $Version) {
            throw "Unexpected portable executable metadata: $($pInfo.ProductName) $($pInfo.ProductVersion)"
        }
        Write-Host "[PASS] bin\64bit\PlayTape.exe metadata verified ($($pInfo.ProductName) $($pInfo.ProductVersion))" -ForegroundColor Green

        # Check FFmpeg CLI
        $pFFmpeg = Join-Path $testPortable "bin\64bit\ffmpeg.exe"
        $pFFprobe = Join-Path $testPortable "bin\64bit\ffprobe.exe"
        if (-not (Test-Path $pFFmpeg) -or -not (Test-Path $pFFprobe)) {
            throw "Bundled ffmpeg.exe or ffprobe.exe is missing from portable bin\64bit!"
        }
        Write-Host "[PASS] Bundled ffmpeg.exe and ffprobe.exe present" -ForegroundColor Green

        foreach ($obsModule in @("libobs-d3d11.dll", "libobs-winrt.dll")) {
            if (-not (Test-Path -LiteralPath (Join-Path $testPortable "bin\64bit\$obsModule"))) {
                throw "Portable package is missing the OBS graphics/capture module $obsModule."
            }
        }
        Write-Host "[PASS] OBS graphics and WinRT modules present" -ForegroundColor Green

        # Check core plugins
        $pCoreDll = Join-Path $testPortable "core\playtape-core\playtape-core.dll"
        $pCapDll = Join-Path $testPortable "core\win-capture\win-capture.dll"
        if (-not (Test-Path $pCoreDll) -or -not (Test-Path $pCapDll)) {
            throw "Required core plugin DLLs (playtape-core, win-capture) missing from portable package!"
        }
        Write-Host "[PASS] Core plugins verified (playtape-core, win-capture)" -ForegroundColor Green

        foreach ($qtModule in @("Qt6Multimedia.dll", "Qt6MultimediaWidgets.dll")) {
            if (-not (Test-Path -LiteralPath (Join-Path $testPortable "bin\64bit\$qtModule"))) {
                throw "Portable package is missing the Qt module $qtModule required by playtape-core."
            }
        }
        Write-Host "[PASS] Qt Multimedia modules required by playtape-core present" -ForegroundColor Green
        if (-not (Test-Path -LiteralPath (Join-Path $testPortable "THIRD_PARTY_NOTICES.md")) -or
            -not (Test-Path -LiteralPath (Join-Path $testPortable "licenses\obs-deps")) -or
            -not (Test-Path -LiteralPath (Join-Path $testPortable "licenses\qt6")) -or
            -not (Test-Path -LiteralPath (Join-Path $testPortable "licenses\cef\LICENSE.txt"))) {
            throw "Portable package is missing third-party notices or dependency license texts."
        }
        Write-Host "[PASS] Third-party notices and dependency license texts present" -ForegroundColor Green

        # C-06: win-capture hooks must be the signed official OBS binaries.
        $pHookRoot = Join-Path $testPortable "core\win-capture\data"
        foreach ($hook in $ObsHooks.Files) {
            Assert-ObsHookFile -Path (Join-Path $pHookRoot $hook.Name) -ExpectedSha256 $hook.Sha256
        }
        Write-Host "[PASS] Signed OBS $($ObsHooks.Version) capture hooks verified in portable package" -ForegroundColor Green

        # Check no PDB files in package
        $pdbs = @(Get-ChildItem -Path $testPortable -Recurse -Filter "*.pdb")
        if ($pdbs.Count -gt 0) {
            throw "Found $($pdbs.Count) .pdb debug symbol files in portable package! Standard releases must exclude PDBs."
        }
        Write-Host "[PASS] Zero .pdb debug symbols present in package" -ForegroundColor Green

        Assert-EncoderRuntime $testPortable
        foreach ($notice in $requiredNotices) {
            if (-not (Test-Path -LiteralPath (Join-Path $testPortable $notice) -PathType Leaf)) {
                throw "Portable package is missing a required third-party notice: $notice"
            }
        }
        $testBins = @(Get-PackagedTestExecutables $testPortable)
        if ($testBins.Count -gt 0) {
            throw "Found test executables in portable package: $($testBins.Name -join ', ')"
        }
        Write-Host "[PASS] Zero unit test executables in portable package" -ForegroundColor Green

        $portableObsLaunchers = @(Get-ChildItem -Path $testPortable -Recurse -File |
            Where-Object { $_.Name -in @("obs64.exe", "obs32.exe") })
        if ($portableObsLaunchers.Count -gt 0) {
            throw "Found OBS launchers in portable package: $($portableObsLaunchers.FullName -join ', ')"
        }
        $portablePrivateFiles = @(Get-ChildItem -Path $testPortable -Recurse -File |
            Where-Object { $_.Extension -in @(".log", ".dmp") })
        if ($portablePrivateFiles.Count -gt 0) {
            throw "Found private log/dump files in portable package: $($portablePrivateFiles.Name -join ', ')"
        }
        Write-Host "[PASS] No OBS launchers or private logs in portable package" -ForegroundColor Green

        # Check license files
        $pLic = Join-Path $testPortable "LICENSE"
        if (-not (Test-Path $pLic)) {
            throw "LICENSE file is missing from portable root!"
        }
        Write-Host "[PASS] LICENSE file verified" -ForegroundColor Green

    } finally {
        Remove-TestDirectory $testPortable
    }
}

# 4. Test Windows Installer (Silent install, file validation, silent uninstall)
Write-Host "`n--- Testing Windows Installer ---" -ForegroundColor Cyan
$testInstall = Join-Path $env:TEMP "playtape_test_install_$([System.Guid]::NewGuid().ToString('N'))"
$instUninstaller = Join-Path $testInstall "unins000.exe"
$uninstallArgs = @("/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART")
$uninstallAttempted = $false

try {
    Write-Host "Running silent installation into: $testInstall..."
    $process = Start-Process -FilePath $installerPath -ArgumentList "/VERYSILENT", "/DIR=`"$testInstall`"", "/NOICONS", "/SUPPRESSMSGBOXES", "/NORESTART", "/NOCLOSEAPPLICATIONS" -WindowStyle Hidden -Wait -PassThru
    if ($process.ExitCode -ne 0) {
        throw "Installer exited with non-zero code: $($process.ExitCode)"
    }
    Write-Host "[PASS] Silent installation finished successfully" -ForegroundColor Green

    # Validate installed files
    $instExe = Join-Path $testInstall "bin\64bit\PlayTape.exe"
    $instCoreDll = Join-Path $testInstall "core\playtape-core\playtape-core.dll"
    $instFFmpeg = Join-Path $testInstall "bin\64bit\ffmpeg.exe"
    $instFFprobe = Join-Path $testInstall "bin\64bit\ffprobe.exe"

    if (-not (Test-Path $instExe)) {
        throw "Installed PlayTape.exe not found at $instExe"
    }
    if (-not (Test-Path $instUninstaller)) {
        throw "unins000.exe not found at $instUninstaller"
    }
    if (-not (Test-Path $instCoreDll)) {
        throw "playtape-core.dll not found at $instCoreDll"
    }
    if (-not (Test-Path $instFFmpeg) -or -not (Test-Path $instFFprobe)) {
        throw "The installed package must contain ffmpeg.exe and ffprobe.exe."
    }
    foreach ($obsModule in @("libobs-d3d11.dll", "libobs-winrt.dll")) {
        if (-not (Test-Path -LiteralPath (Join-Path $testInstall "bin\64bit\$obsModule"))) {
            throw "The installed package is missing the OBS graphics/capture module $obsModule."
        }
    }
    if (-not (Test-Path -LiteralPath (Join-Path $testInstall "bin\64bit\tls\qschannelbackend.dll"))) {
        throw "The installed package is missing the Qt TLS backend."
    }
    foreach ($qtModule in @("Qt6Multimedia.dll", "Qt6MultimediaWidgets.dll")) {
        if (-not (Test-Path -LiteralPath (Join-Path $testInstall "bin\64bit\$qtModule"))) {
            throw "The installed package is missing the Qt module $qtModule required by playtape-core."
        }
    }
    if (-not (Test-Path -LiteralPath (Join-Path $testInstall "THIRD_PARTY_NOTICES.md")) -or
        -not (Test-Path -LiteralPath (Join-Path $testInstall "licenses\obs-deps")) -or
        -not (Test-Path -LiteralPath (Join-Path $testInstall "licenses\qt6")) -or
        -not (Test-Path -LiteralPath (Join-Path $testInstall "licenses\cef\LICENSE.txt"))) {
        throw "The installed package is missing third-party notices or dependency license texts."
    }
    $exeInfo = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($instExe)
    if ($exeInfo.ProductName -ne "PlayTape" -or $exeInfo.ProductVersion -ne $Version) {
        throw "Unexpected installed executable metadata: $($exeInfo.ProductName) $($exeInfo.ProductVersion)"
    }
    Write-Host "[PASS] Installed files and uninstaller verified" -ForegroundColor Green

    # C-06: the installer must carry the same signed OBS hooks.
    $instHookRoot = Join-Path $testInstall "core\win-capture\data"
    foreach ($hook in $ObsHooks.Files) {
        Assert-ObsHookFile -Path (Join-Path $instHookRoot $hook.Name) -ExpectedSha256 $hook.Sha256
    }
    Write-Host "[PASS] Signed OBS $($ObsHooks.Version) capture hooks verified in installed files" -ForegroundColor Green

    foreach ($developerItem in @("config", "portable_mode.txt", "PlayTape.bat")) {
        if (Test-Path -LiteralPath (Join-Path $testInstall $developerItem)) {
            throw "The installer contains a portable item: $developerItem"
        }
    }

    # Verify no PDBs
    $instPdbs = @(Get-ChildItem -Path $testInstall -Recurse -Filter "*.pdb")
    if ($instPdbs.Count -gt 0) {
        throw "Found $($instPdbs.Count) .pdb files in installed directory!"
    }
    Write-Host "[PASS] Zero .pdb debug symbols in installed files" -ForegroundColor Green

    Assert-EncoderRuntime $testInstall
    foreach ($notice in $requiredNotices) {
        if (-not (Test-Path -LiteralPath (Join-Path $testInstall $notice) -PathType Leaf)) {
            throw "Installed package is missing a required third-party notice: $notice"
        }
    }
    $instTestBins = @(Get-PackagedTestExecutables $testInstall)
    if ($instTestBins.Count -gt 0) {
        throw "Found test executables in installed files: $($instTestBins.Name -join ', ')"
    }
    Write-Host "[PASS] Zero unit test executables in installed files" -ForegroundColor Green

    $instObsLaunchers = @(Get-ChildItem -Path $testInstall -Recurse -File |
        Where-Object { $_.Name -in @("obs64.exe", "obs32.exe") })
    if ($instObsLaunchers.Count -gt 0) {
        throw "Found OBS launchers in installed files: $($instObsLaunchers.FullName -join ', ')"
    }
    $instPrivateFiles = @(Get-ChildItem -Path $testInstall -Recurse -File |
        Where-Object { $_.Extension -in @(".log", ".dmp") })
    if ($instPrivateFiles.Count -gt 0) {
        throw "Found private log/dump files in installed files: $($instPrivateFiles.Name -join ', ')"
    }
    Write-Host "[PASS] No OBS launchers or private logs in installed files" -ForegroundColor Green

    # Test silent uninstallation
    Write-Host "Running silent uninstallation via unins000.exe..."
    $uninstallAttempted = $true
    $uninstProc = Start-Process -FilePath $instUninstaller -ArgumentList $uninstallArgs -WindowStyle Hidden -Wait -PassThru
    if ($uninstProc.ExitCode -ne 0) {
        throw "Uninstaller exited with non-zero code: $($uninstProc.ExitCode)"
    }
    Start-Sleep -Seconds 2

    if (Test-Path $instExe) {
        throw "PlayTape.exe was not removed by the uninstaller!"
    }
    Write-Host "[PASS] Silent uninstallation cleanly removed installed binaries" -ForegroundColor Green

} finally {
    if (-not $uninstallAttempted -and (Test-Path -LiteralPath $instUninstaller)) {
        Start-Process -FilePath $instUninstaller -ArgumentList $uninstallArgs -WindowStyle Hidden -Wait
    }
    if (-not (Test-Path -LiteralPath $instUninstaller)) {
        Remove-TestDirectory $testInstall
    }
}

Write-Host "`n=== All Distribution Verifications PASSED Successfully! ===" -ForegroundColor Green
exit 0
