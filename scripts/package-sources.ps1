<#
.SYNOPSIS
  REL-01: create the corresponding-source archive and manifest for one PlayTape build.
.DESCRIPTION
  Archives the committed source tree at -Commit (default HEAD) with its pinned submodules,
  writes SHA-256 and a
  source manifest with the OBS base, dependency versions and build instructions.
  Does not publish anything.
.EXAMPLE
  .\scripts\package-sources.ps1 -Version 0.20.0-alpha.1
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$Version,
    [string]$Commit = "HEAD",
    [string]$OutDir = "dist",
    [switch]$AllowDirty
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = (Get-Item "$PSScriptRoot\..").FullName
Set-Location $repoRoot

$commitHash = (git rev-parse --verify "$Commit^{commit}")
if ($LASTEXITCODE -ne 0 -or -not $commitHash) {
    throw "Cannot resolve source commit: $Commit"
}
$commitHash = $commitHash.Trim()
$versionText = (& git show "${commitHash}:plugins/playtape-core/playtape-version.cmake") -join "`n"
if ($LASTEXITCODE -ne 0) {
    throw "Cannot read the version at $commitHash."
}
$major = [regex]::Match($versionText, 'PLAYTAPE_VERSION_MAJOR\s+(\d+)').Groups[1].Value
$minor = [regex]::Match($versionText, 'PLAYTAPE_VERSION_MINOR\s+(\d+)').Groups[1].Value
$patch = [regex]::Match($versionText, 'PLAYTAPE_VERSION_PATCH\s+(\d+)').Groups[1].Value
$suffix = [regex]::Match($versionText, 'PLAYTAPE_VERSION_SUFFIX\s+"([^"]*)"').Groups[1].Value
$cmakeVersion = "$major.$minor.$patch"
if ($suffix) { $cmakeVersion += "-$suffix" }
if ($cmakeVersion -ne $Version) {
    throw "Version mismatch: -Version $Version but playtape-version.cmake has $cmakeVersion."
}
if (-not $AllowDirty -and (git status --porcelain)) {
    throw "The working tree is dirty. Commit the candidate before creating its source archive."
}

$commitDate = (git show -s --format=%cI $commitHash).Trim()
$distPath = Join-Path $repoRoot $OutDir
New-Item -ItemType Directory -Force -Path $distPath | Out-Null
$zipPath = Join-Path $distPath "PlayTape-$Version-sources.zip"
$manifestPath = Join-Path $distPath "PlayTape-$Version-SOURCE_MANIFEST.md"

$submodules = & python (Join-Path $PSScriptRoot "archive-source-tree.py") --repo $repoRoot --commit $commitHash --prefix "PlayTape-$Version/" --output $zipPath
if ($LASTEXITCODE -ne 0) {
    throw "Source archiving failed. Verify that the pinned submodule commits are available locally."
}
$submodules = $submodules -join "`n"
$zipHash = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
$manifest = @"
# PlayTape $Version - corresponding source manifest

- PlayTape commit: ``$commitHash``
- Commit date: ``$commitDate``
- Source archive: ``$(Split-Path -Leaf $zipPath)``
- SHA-256: ``$zipHash``
- Base engine: OBS Studio 33.0.1 (``65c320b``), source included in this repository.
- Build dependencies: see ``CMakePresets.json`` for pinned prebuilt packages and
  ``docs/playtape/DEVELOPMENT.md`` for build instructions.
- Build: ``cmake --preset windows-x64``, ``cmake --build --preset windows-x64 --parallel 8``.
- Licensing: GPL-2.0-or-later; see ``COPYING``, ``AUTHORS`` and ``docs/playtape/LICENSING.md``.

## Submodules

``````
$submodules
``````

This archive includes the committed PlayTape/OBS tree and its pinned submodule sources.
It does not include the source trees and build inputs for the separately distributed
prebuilt dependencies (such as Qt, FFmpeg or CEF); see
``docs/playtape/release/DEPENDENCY_SOURCES.md``.
"@
[System.IO.File]::WriteAllText($manifestPath, $manifest, (New-Object System.Text.UTF8Encoding($false)))

$size = [math]::Round((Get-Item -LiteralPath $zipPath).Length / 1MB, 2)
Write-Host "Source archive: $zipPath ($size MB)" -ForegroundColor Green
Write-Host "SHA-256: $zipHash" -ForegroundColor Green
Write-Host "Manifest: $manifestPath" -ForegroundColor Green
exit 0
