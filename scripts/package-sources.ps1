<#
.SYNOPSIS
  REL-01: create the corresponding-source archive and manifest for one PlayTape build.
.DESCRIPTION
  Archives the committed source tree at -Commit (default HEAD), writes SHA-256 and a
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

$versionFile = Join-Path $repoRoot "plugins\playtape-core\playtape-version.cmake"
$versionText = Get-Content -LiteralPath $versionFile -Raw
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

$commitHash = (git rev-parse --verify "$Commit^{commit}").Trim()
$commitDate = (git show -s --format=%cI $commitHash).Trim()
$distPath = Join-Path $repoRoot $OutDir
New-Item -ItemType Directory -Force -Path $distPath | Out-Null
$zipPath = Join-Path $distPath "PlayTape-$Version-sources.zip"
$manifestPath = Join-Path $distPath "PlayTape-$Version-SOURCE_MANIFEST.md"

if (Test-Path -LiteralPath $zipPath) {
    Remove-Item -LiteralPath $zipPath -Force
}
& git archive --format=zip --prefix="PlayTape-$Version/" -o $zipPath $commitHash
if ($LASTEXITCODE -ne 0) {
    throw "git archive failed with exit code $LASTEXITCODE."
}

$submodules = (& git submodule status --recursive) -join "`n"
$zipHash = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
$manifest = @"
# PlayTape $Version - corresponding source manifest

- PlayTape commit: ``$commitHash``
- Commit date: ``$commitDate``
- Source archive: ``$(Split-Path -Leaf $zipPath)``
- SHA-256: ``$zipHash``
- Base engine: OBS Studio 33.0.1 (``65c320b``), source included in this repository.
- Dependencies: see ``CMakePresets.json`` (obs-deps and CEF versions are pinned there) and
  ``docs/playtape/DEVELOPMENT.md``. Qt, FFmpeg and CEF are downloaded as prebuilt dependencies;
  their exact versions and source locations are listed in the pinned preset.
- Build: ``cmake --preset windows-x64``, ``cmake --build --preset windows-x64 --parallel 8``.
- Licensing: GPL-2.0-or-later; see ``COPYING``, ``AUTHORS`` and ``docs/playtape/LICENSING.md``.

## Submodules

``````
$submodules
``````

This archive contains the PlayTape/OBS source at the commit above. It does not contain
prebuilt Qt/FFmpeg/CEF binaries; use the pinned dependency versions or obtain their sources
from the locations named in ``CMakePresets.json``.
"@
[System.IO.File]::WriteAllText($manifestPath, $manifest, (New-Object System.Text.UTF8Encoding($false)))

$size = [math]::Round((Get-Item -LiteralPath $zipPath).Length / 1MB, 2)
Write-Host "Source archive: $zipPath ($size MB)" -ForegroundColor Green
Write-Host "SHA-256: $zipHash" -ForegroundColor Green
Write-Host "Manifest: $manifestPath" -ForegroundColor Green
exit 0
