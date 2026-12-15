<#
.SYNOPSIS
  Builds and (optionally) publishes a GitHub Release for PlayTape (REL-03).

.DESCRIPTION
  Verifies that the version was bumped in plugins/playtape-core/playtape-version.cmake,
  packages an existing PlayTape build as a Windows installer, verifies it, writes its SHA-256 checksum
  and release notes (from the newest STATUS.md journal entry unless -NotesFile is given).

  Uploads to GitHub Releases require -Publish. The release is always created as a draft first, every uploaded
  asset is compared with the local file (name, size, SHA-256), and only -PublishNow then makes it public.
  Without -PublishNow the verified draft stays private for a last look.

.EXAMPLE
  .\scripts\release.ps1 -Version 0.20.0-alpha.1
  .\scripts\release.ps1 -Version 0.20.0-alpha.1 -Publish
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$Version,

    [string]$DistDir = "dist",
    [string]$BuildDir = "build_x64",
    [string]$NotesFile = "",
    [switch]$SkipBuild,
    [switch]$Publish,
    [switch]$PublishNow,
    [string]$SourcesManifest = ""   # tests only; default docs\playtape\release\dependency-sources.json
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = (Get-Item "$PSScriptRoot\..").FullName
Set-Location $repoRoot
. (Join-Path $PSScriptRoot "release-assets.ps1")
if ($SourcesManifest) { $env:PT_SOURCES_MANIFEST = $SourcesManifest }

# 1. The version must already be bumped with scripts/bump-version.ps1.
$versionFile = Join-Path $repoRoot "plugins\playtape-core\playtape-version.cmake"
$versionText = Get-Content -LiteralPath $versionFile -Raw
$major = [regex]::Match($versionText, 'PLAYTAPE_VERSION_MAJOR\s+(\d+)').Groups[1].Value
$minor = [regex]::Match($versionText, 'PLAYTAPE_VERSION_MINOR\s+(\d+)').Groups[1].Value
$patch = [regex]::Match($versionText, 'PLAYTAPE_VERSION_PATCH\s+(\d+)').Groups[1].Value
$suffix = [regex]::Match($versionText, 'PLAYTAPE_VERSION_SUFFIX\s+"([^"]*)"').Groups[1].Value
$cmakeVersion = "$major.$minor.$patch"
if ($suffix) {
    $cmakeVersion += "-$suffix"
}
if ($cmakeVersion -ne $Version) {
    throw "Version mismatch: -Version $Version but playtape-version.cmake has $cmakeVersion. Run scripts/bump-version.ps1 first."
}

$distPath = if ([System.IO.Path]::IsPathRooted($DistDir)) { $DistDir } else { Join-Path $repoRoot $DistDir }
New-Item -ItemType Directory -Force -Path $distPath | Out-Null

# 2. Build and verify packages (unless the caller already did it).
if (-not $SkipBuild) {
    & (Join-Path $PSScriptRoot "package-portable.ps1") -StageOnly -Version $Version -BuildDir $BuildDir -OutDir $DistDir
    if ($LASTEXITCODE -ne 0) { throw "Installer staging failed." }
    & (Join-Path $PSScriptRoot "build-installer.ps1") -Version $Version -OutDir $DistDir
    if ($LASTEXITCODE -ne 0) { throw "Installer build failed." }
    & (Join-Path $PSScriptRoot "verify-package.ps1") -InstallerOnly -NoInstall -Version $Version -DistDir $DistDir
    if ($LASTEXITCODE -ne 0) { throw "Installer verification failed." }
}

$setupPath = Join-Path $distPath "PlayTape-Setup-$Version-win-x64.exe"
if (-not (Test-Path -LiteralPath $setupPath -PathType Leaf)) {
    throw "Missing release installer: $setupPath"
}
$setupInfo = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($setupPath)
if (([string]$setupInfo.ProductName).Trim() -ne "PlayTape" -or
    ([string]$setupInfo.ProductVersion).Trim() -ne $Version) {
    throw "Unexpected installer metadata: $($setupInfo.ProductName) $($setupInfo.ProductVersion)"
}

# 3. SHA-256 checksums for this release.
$checksumsPath = Join-Path $distPath "SHA256SUMS-$Version.txt"
$sourceArchive = Join-Path $distPath "PlayTape-$Version-sources.zip"
$sourceManifest = Join-Path $distPath "PlayTape-$Version-SOURCE_MANIFEST.md"
$hasArchive = Test-Path -LiteralPath $sourceArchive -PathType Leaf
$hasManifest = Test-Path -LiteralPath $sourceManifest -PathType Leaf
if ($hasArchive -ne $hasManifest -or ($Publish -and -not $hasArchive)) {
    throw "Corresponding source archive and manifest must be present together. Run package-sources.ps1 for this candidate."
}
$portablePath = Join-Path $distPath "PlayTape-$Version-win-x64-portable.zip"
if (-not (Test-Path -LiteralPath $portablePath -PathType Leaf)) {
    throw "Missing portable package: $portablePath"
}
$files = @($setupPath, $portablePath)
if ($hasArchive) {
    $archiveHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $sourceArchive).Hash.ToLowerInvariant()
    $manifest = Get-Content -LiteralPath $sourceManifest -Raw
    $candidate = (git rev-parse --verify HEAD).Trim()
    $manifestCommit = [regex]::Match($manifest, '(?m)^- PlayTape commit: .([0-9a-f]{40}).').Groups[1].Value
    $manifestHash = [regex]::Match($manifest, '(?m)^- SHA-256: .([0-9a-f]{64}).').Groups[1].Value
    if ($manifestCommit -ne $candidate -or $manifestHash -ne $archiveHash) {
        throw "Source manifest does not match the candidate commit or archive hash."
    }
    $files += $sourceArchive, $sourceManifest
}
# REL-01: sources of the prebuilt GPL/LGPL/MPL libraries. The folder must match the manifest exactly:
# nothing partial, stray or unverified is attached.
$sourcesDir = Join-Path $distPath "dependency-sources"
$dependencySources = @()
if ($Publish -or (Test-Path -LiteralPath $sourcesDir)) {
    python -I (Join-Path $PSScriptRoot "dependency_sources.py") verify $sourcesDir
    if ($LASTEXITCODE -ne 0) {
        throw "Dependency sources are not verified. Run scripts\fetch-dependency-sources.ps1 (REL-01)."
    }
    $dependencySources = @(Get-ChildItem -LiteralPath $sourcesDir -File | ForEach-Object { $_.FullName })
}
$files += $dependencySources
$files | ForEach-Object {
    $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $_).Hash.ToLowerInvariant()
    "$hash  $(Split-Path -Leaf $_)"
} | Set-Content -LiteralPath $checksumsPath -Encoding ASCII
Write-Host "Checksums: $checksumsPath" -ForegroundColor Green

# 4. Release notes: explicit file or the newest STATUS.md journal entry.
$notesPath = Join-Path $distPath "RELEASE_NOTES-$Version.md"
if ($NotesFile) {
    if (-not (Test-Path -LiteralPath $NotesFile)) {
        throw "Notes file not found: $NotesFile"
    }
    Copy-Item -LiteralPath $NotesFile -Destination $notesPath -Force
} else {
    $statusLines = Get-Content -LiteralPath (Join-Path $repoRoot "docs\playtape\STATUS.md")
    $journalStart = ($statusLines | Select-String -Pattern '^## Dziennik zmian' | Select-Object -First 1).LineNumber
    if (-not $journalStart) {
        throw "Cannot find '## Dziennik zmian' in STATUS.md."
    }
    $entry = New-Object System.Collections.Generic.List[string]
    for ($i = $journalStart; $i -lt $statusLines.Count; $i++) {
        $line = $statusLines[$i]
        if ($line -match '^- ') {
            if ($entry.Count -gt 0) { break }
            $entry.Add($line)
        } elseif ($entry.Count -gt 0) {
            if ($line -match '^## ' -or ($line.Trim() -eq '' -and $entry.Count -gt 0)) { break }
            $entry.Add($line)
        }
    }
    $notes = @()
    $notes += "# PlayTape $Version"
    $notes += ""
    $notes += "Zobacz pełny dziennik w ``docs/playtape/STATUS.md``."
    $notes += ""
    $notes += ($entry -join "`n")
    $notes | Set-Content -LiteralPath $notesPath -Encoding UTF8
}
Write-Host "Release notes: $notesPath" -ForegroundColor Green

# 5. Publish only on explicit request.
if (-not $Publish) {
    Write-Host ""
    Write-Host "Local release prepared. Re-run with -Publish to create a GitHub Release (draft)." -ForegroundColor Yellow
    return
}

$gh = Get-Command gh -ErrorAction SilentlyContinue
if (-not $gh) {
    throw "GitHub CLI (gh) is required for -Publish."
}

$tagCommit = git rev-parse --verify "refs/tags/v$Version^{commit}" 2>$null
if ($LASTEXITCODE -ne 0 -or $tagCommit -ne $manifestCommit) {
    throw "The local release tag must point to the commit recorded in the source manifest."
}
$uploads = @($setupPath, $portablePath, $sourceArchive, $sourceManifest, $checksumsPath) + $dependencySources
$releaseArgs = @("release", "create", "v$Version") + $uploads + @(
    "--repo", "9Erza/PlayTape",
    "--verify-tag",
    "--draft",
    "--title", "PlayTape $Version",
    "--notes-file", $notesPath
)
if ($suffix) {
    $releaseArgs += "--prerelease"
}
& $gh.Source @releaseArgs
if ($LASTEXITCODE -ne 0) {
    throw "gh release create failed with exit code $LASTEXITCODE."
}
$draft = & $gh.Source release view "v$Version" --repo 9Erza/PlayTape --json isDraft,assets | ConvertFrom-Json
if (-not $draft.isDraft) { throw "Release v$Version is not a draft; refusing to continue." }
Assert-ReleaseAssets -Files $uploads -Release $draft
Write-Host "Draft v$Version verified: $($uploads.Count) assets match the local files." -ForegroundColor Green
if (-not $PublishNow) {
    Write-Host "Left as a draft. Publish with: gh release edit v$Version --repo 9Erza/PlayTape --draft=false" -ForegroundColor Yellow
    return
}
& $gh.Source release edit "v$Version" --repo 9Erza/PlayTape --draft=false
if ($LASTEXITCODE -ne 0) {
    throw "gh release edit failed with exit code $LASTEXITCODE."
}
Write-Host "GitHub Release v$Version published." -ForegroundColor Green
