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

function Pass([string]$Name) {
    Write-Host "[PASS] $Name" -ForegroundColor Green
    $script:passed++
}

# REL-18: the release gates for the portable ZIP, source archive and dependency sources (nothing is uploaded).
function Test-PackageGates([string]$Rel) {
    $release = Join-Path $repoRoot "scripts\release.ps1"
    Copy-Item -LiteralPath $exe -Destination (Join-Path $Rel "PlayTape-Setup-$version-win-x64.exe")
    Expect-Failure "release without the portable ZIP" {
        & $release -Version $version -SkipBuild -DistDir $Rel
    } -ExpectedMessage "Missing portable package"

    Set-Content -LiteralPath (Join-Path $Rel "PlayTape-$version-win-x64-portable.zip") -Value "fixture" -Encoding ASCII
    Expect-Failure "publish without source archive" {
        & $release -Version $version -SkipBuild -DistDir $Rel -Publish
    } -ExpectedMessage "source archive and manifest must be present"

    $srcZip = Join-Path $Rel "PlayTape-$version-sources.zip"
    Set-Content -LiteralPath $srcZip -Value "fixture" -Encoding ASCII
    $srcHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $srcZip).Hash.ToLowerInvariant()
    $head = (git rev-parse HEAD).Trim()
    Set-Content -LiteralPath (Join-Path $Rel "PlayTape-$version-SOURCE_MANIFEST.md") -Encoding ASCII -Value @(
        "- PlayTape commit: ``$head``", "- SHA-256: ``$srcHash``")
    Expect-Failure "publish without dependency sources" {
        & $release -Version $version -SkipBuild -DistDir $Rel -Publish
    } -ExpectedMessage "Dependency sources are not verified"
}

# A one-archive manifest served from a local file keeps this test offline.
function New-DependencyFixture([string]$Rel) {
    $tar = Join-Path $tempRoot "dep.tar.gz"
    $src = Join-Path $tempRoot "depsrc"
    New-Item -ItemType Directory -Force -Path (Join-Path $src "dep-1.0") | Out-Null
    Set-Content -LiteralPath (Join-Path $src "dep-1.0\a.c") -Value "int a;" -Encoding ASCII
    & (Join-Path $env:SystemRoot "System32\tar.exe") -czf $tar -C $src dep-1.0
    $tool = Join-Path $repoRoot "scripts\dependency_sources.py"
    $digest = (python -I $tool digest $tar).Trim()
    $manifest = Join-Path $tempRoot "dependency-sources.json"
    $entry = @{ name = "dep.tar.gz"; url = ([System.Uri]$tar).AbsoluteUri; content_sha256 = $digest }
    (@{ sources = @($entry) } | ConvertTo-Json -Depth 4) | Set-Content -LiteralPath $manifest -Encoding ASCII
    $env:PT_SOURCES_MANIFEST = $manifest
    python -I $tool fetch (Join-Path $Rel "dependency-sources") | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "fixture fetch failed" }
    return @{ Manifest = $manifest; Tar = $tar }
}

function Test-DependencySourceGates([string]$Rel) {
    $release = Join-Path $repoRoot "scripts\release.ps1"
    $fixture = New-DependencyFixture $Rel
    $manifest = $fixture.Manifest
    try {
        & $release -Version $version -SkipBuild -DistDir $Rel -SourcesManifest $manifest | Out-Null
        $sums = Get-Content -LiteralPath (Join-Path $Rel "SHA256SUMS-$version.txt") -Raw
        foreach ($expected in @("dep\.tar\.gz", "portable\.zip", "SHA256SUMS-dependency-sources\.txt")) {
            if ($sums -notmatch $expected) { throw "Release checksums do not list $expected." }
        }
        Pass "complete candidate lists ZIP and dependency sources in one checksum file"

        $archive = Join-Path $Rel "dependency-sources\dep.tar.gz"
        Set-Content -LiteralPath $archive -Value "<html>rate limited</html>" -Encoding ASCII
        Expect-Failure "tampered dependency archive" {
            & $release -Version $version -SkipBuild -DistDir $Rel -SourcesManifest $manifest -Publish
        } -ExpectedMessage "Dependency sources are not verified"
        Copy-Item -LiteralPath $fixture.Tar -Destination $archive -Force
        Set-Content -LiteralPath (Join-Path $Rel "dependency-sources\stray.txt") -Value "x" -Encoding ASCII
        Expect-Failure "stray file among dependency sources" {
            & $release -Version $version -SkipBuild -DistDir $Rel -SourcesManifest $manifest -Publish
        } -ExpectedMessage "Dependency sources are not verified"
    } finally {
        Remove-Item Env:PT_SOURCES_MANIFEST -ErrorAction SilentlyContinue
    }
}

function Test-DraftAssetGates {
    . (Join-Path $repoRoot "scripts\release-assets.ps1")
    $local = Join-Path $tempRoot "asset.bin"
    Set-Content -LiteralPath $local -Value "asset" -Encoding ASCII
    $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $local).Hash.ToLowerInvariant()
    $size = (Get-Item -LiteralPath $local).Length
    function New-Asset($Size, $Digest, $State = "uploaded") {
        [pscustomobject]@{ name = "asset.bin"; state = $State; size = $Size; digest = $Digest }
    }
    $good = New-Asset $size "sha256:$hash"
    Assert-ReleaseAssets -Files @($local) -Release ([pscustomobject]@{ assets = @($good) })
    Pass "matching draft assets accepted"
    $bad = @{
        "asset missing from the draft" = @()
        "unexpected extra asset"       = @($good, [pscustomobject]@{ name = "extra.bin"; state = "uploaded"; size = 1; digest = "sha256:0" })
        "corrupted upload (digest)"    = @(New-Asset $size "sha256:$('0' * 64)")
        "truncated upload (size)"      = @(New-Asset 1 "sha256:$hash")
        "upload not finished"          = @(New-Asset $size "sha256:$hash" "starter")
    }
    foreach ($name in $bad.Keys) {
        Expect-Failure $name { Assert-ReleaseAssets -Files @($local) -Release ([pscustomobject]@{ assets = $bad[$name] }) }
    }
    $releaseText = Get-Content -LiteralPath (Join-Path $repoRoot "scripts\release.ps1") -Raw
    if ($releaseText -notmatch '(?s)"release", "create".*?"--draft"') { throw "release.ps1 must create the release as a draft." }
    if ($releaseText -match 'if \(-not \$PublishNow\)\s*\{\s*\$releaseArgs') { throw "release.ps1 must not make --draft optional." }
    Pass "release.ps1 always creates a draft first"
}

function Test-ReleaseGates {
    $rel = Join-Path $tempRoot "release-dist"
    New-Item -ItemType Directory -Force -Path $rel | Out-Null
    Test-PackageGates $rel
    Test-DependencySourceGates $rel
    Test-DraftAssetGates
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

    $hooked = New-Staging "leftover-hook" $false $false $false $false
    New-Item -ItemType Directory -Force -Path (Join-Path $hooked "core\win-capture\data") | Out-Null
    Set-Content -LiteralPath (Join-Path $hooked "core\win-capture\data\graphics-hook64.dll") -Value "fixture" -Encoding ASCII
    Expect-Failure "leftover capture hook in staging" {
        & (Join-Path $repoRoot "scripts\build-installer.ps1") -Version $version -StagingDir $hooked -OutDir $out
    } -ExpectedMessage "injection or hooking components"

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

    Test-ReleaseGates
    Write-Host "NOT COVERED: live gh upload (needs a real draft release) and the ISCC compiler failure." -ForegroundColor Yellow
    Write-Host "REL-09 release guard tests: $passed PASS, 0 FAIL" -ForegroundColor Green
    exit 0
} finally {
    if (Test-Path -LiteralPath $tempRoot) {
        Remove-Item -LiteralPath $tempRoot -Recurse -Force
    }
}
