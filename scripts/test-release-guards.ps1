<#
.SYNOPSIS
  REL-09 guard tests for the release scripts. They never run the installer.
.DESCRIPTION
  Exercises the version/staging/portable/OBS-launcher guards that protect the
  installer build. Run locally before a release candidate:
    .\scripts\test-release-guards.ps1
#>
[CmdletBinding()]
param(
    [string]$ExePath = "build_x64\rundir\RelWithDebInfo\bin\64bit\PlayTape.exe"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = (Get-Item "$PSScriptRoot\..").FullName
Set-Location $repoRoot
. (Join-Path $PSScriptRoot "encoder-runtime.ps1")
. (Join-Path $PSScriptRoot "obs-hooks.ps1") | Out-Null

$exe = Join-Path $repoRoot $ExePath
if (-not (Test-Path -LiteralPath $exe)) {
    throw "Guard tests need a built PlayTape.exe at $exe"
}
$version = [string]([System.Diagnostics.FileVersionInfo]::GetVersionInfo($exe).ProductVersion)
if ([string]::IsNullOrWhiteSpace($version)) {
    throw "Cannot read ProductVersion from $exe"
}
$tempRoot = Join-Path $env:TEMP "playtape_release_guard_$([System.Guid]::NewGuid().ToString('N'))"
New-Item -ItemType Directory -Force -Path $tempRoot | Out-Null
$passed = 0

function New-Staging([string]$Name, [bool]$WithConfig, [bool]$WithPortableMarker, [bool]$WithObsLauncher, [bool]$WithLog) {
    $staging = Join-Path $tempRoot $Name
    New-Item -ItemType Directory -Force -Path (Join-Path $staging "bin\64bit") | Out-Null
    New-Item -ItemType Directory -Force -Path (Join-Path $staging "core\playtape-core") | Out-Null
    New-Item -ItemType Directory -Force -Path (Join-Path $staging "core\win-capture") | Out-Null
    Copy-Item -LiteralPath $exe -Destination (Join-Path $staging "bin\64bit\PlayTape.exe")
    foreach ($required in @("bin\64bit\ffmpeg.exe", "bin\64bit\ffprobe.exe",
                            "bin\64bit\libobs-d3d11.dll", "bin\64bit\libobs-winrt.dll",
                            "core\playtape-core\playtape-core.dll",
                            "core\win-capture\win-capture.dll")) {
        Set-Content -LiteralPath (Join-Path $staging $required) -Value "guard fixture" -Encoding ASCII
    }
    foreach ($file in $EncoderRuntimeFiles) {
        $path = Join-Path $staging $file
        New-Item -ItemType Directory -Force -Path (Split-Path $path) | Out-Null
        Set-Content -LiteralPath $path -Value "guard fixture" -Encoding ASCII
    }
    if ($WithConfig) {
        New-Item -ItemType Directory -Force -Path (Join-Path $staging "config") | Out-Null
    }
    if ($WithPortableMarker) {
        Set-Content -LiteralPath (Join-Path $staging "portable_mode.txt") -Value "PlayTape Portable Mode" -Encoding ASCII
    }
    if ($WithObsLauncher) {
        Copy-Item -LiteralPath $exe -Destination (Join-Path $staging "bin\64bit\obs64.exe")
    }
    if ($WithLog) {
        Set-Content -LiteralPath (Join-Path $staging "bin\64bit\capture_suite.log") -Value "private" -Encoding ASCII
    }
    return $staging
}

function Expect-Failure([string]$Name, [scriptblock]$Action, [string]$ExpectedMessage = "") {
    $failed = $false
    try {
        & $Action
    } catch {
        if ($ExpectedMessage -and -not $_.Exception.Message.Contains($ExpectedMessage)) {
            throw "Guard test $Name failed for an unexpected reason: $($_.Exception.Message)"
        }
        $failed = $true
    }
    if (-not $failed) {
        throw "Guard test '$Name' did not fail as expected."
    }
    Write-Host "[PASS] $Name" -ForegroundColor Green
    $script:passed++
}

try {
    $out = Join-Path $tempRoot "out"
    New-Item -ItemType Directory -Force -Path $out | Out-Null

    $valid = New-Staging "valid" $false $false $false $false
    Expect-Failure "version mismatch" {
        & (Join-Path $repoRoot "scripts\build-installer.ps1") -Version "9.9.9" -StagingDir $valid -OutDir $out
    }
    Expect-Failure "release version mismatch" {
        & (Join-Path $repoRoot "scripts\release.ps1") -Version "9.9.9" -SkipBuild -DistDir (Join-Path $tempRoot "release-dist")
    }

    $empty = Join-Path $tempRoot "empty"
    New-Item -ItemType Directory -Force -Path $empty | Out-Null
    Expect-Failure "missing staged PlayTape.exe" {
        & (Join-Path $repoRoot "scripts\build-installer.ps1") -Version $version -StagingDir $empty -OutDir $out
    }

    $noGraphics = New-Staging "missing-graphics" $false $false $false $false
    Remove-Item -LiteralPath (Join-Path $noGraphics "bin\64bit\libobs-d3d11.dll") -Force
    Expect-Failure "missing OBS graphics module" {
        & (Join-Path $repoRoot "scripts\build-installer.ps1") -Version $version -StagingDir $noGraphics -OutDir $out
    }

    foreach ($probe in $EncoderProbeNames) {
        $fixture = New-Staging "misplaced-$probe" $false $false $false $false
        Move-Item -LiteralPath (Join-Path $fixture "bin\64bit\$probe") -Destination $fixture
        Expect-Failure "$probe absent from executable directory" {
            & (Join-Path $repoRoot "scripts\build-installer.ps1") -Version $version -StagingDir $fixture -OutDir $out
        } -ExpectedMessage "missing a required encoder runtime file: bin\64bit\$probe"
    }

    $dev = New-Staging "dev-config" $true $false $false $false
    Expect-Failure "developer config in staging" {
        & (Join-Path $repoRoot "scripts\build-installer.ps1") -Version $version -StagingDir $dev -OutDir $out
    }

    $portable = New-Staging "portable-marker" $false $true $false $false
    Expect-Failure "portable marker in staging" {
        & (Join-Path $repoRoot "scripts\build-installer.ps1") -Version $version -StagingDir $portable -OutDir $out
    }

    $obs = New-Staging "obs-launcher" $false $false $true $false
    Expect-Failure "OBS launcher in staging" {
        & (Join-Path $repoRoot "scripts\build-installer.ps1") -Version $version -StagingDir $obs -OutDir $out
    }

    $log = New-Staging "private-log" $false $false $false $true
    Expect-Failure "private log in staging" {
        & (Join-Path $repoRoot "scripts\build-installer.ps1") -Version $version -StagingDir $log -OutDir $out
    }

    $emptyDist = Join-Path $tempRoot "empty-dist"
    New-Item -ItemType Directory -Force -Path $emptyDist | Out-Null
    $verify = Start-Process -FilePath "powershell.exe" -ArgumentList @(
        "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
        (Join-Path $repoRoot "scripts\verify-package.ps1"),
        "-Version", $version, "-DistDir", $emptyDist, "-InstallerOnly", "-NoInstall"
    ) -WindowStyle Hidden -Wait -PassThru
    if ($verify.ExitCode -eq 0) {
        throw "verify-package accepted an empty distribution."
    }
    Write-Host "[PASS] missing installer rejected by verify-package" -ForegroundColor Green
    $passed++

    Write-Host "NOT COVERED: ISCC compiler failure (needs a controlled fake compiler)." -ForegroundColor Yellow
    Write-Host "REL-09 release guard tests: $passed PASS, 0 FAIL" -ForegroundColor Green
    exit 0
} finally {
    if (Test-Path -LiteralPath $tempRoot) {
        Remove-Item -LiteralPath $tempRoot -Recurse -Force
    }
}
