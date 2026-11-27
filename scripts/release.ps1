<#
.SYNOPSIS
  Builds and (optionally) publishes a GitHub Release for PlayTape (REL-03).

.DESCRIPTION
  Verifies that the version was bumped in plugins/playtape-core/playtape-version.cmake,
  builds the portable ZIP + installer, verifies the packages, writes SHA-256 checksums
  and release notes (from the newest STATUS.md journal entry unless -NotesFile is given).

  Nothing is sent to the network unless -Publish is set. With -Publish the release is
  created as a draft by default; add -PublishNow to publish it immediately.

.EXAMPLE
  .\scripts\release.ps1 -Version 0.19.0
  .\scripts\release.ps1 -Version 0.19.0 -Publish
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$Version,

    [string]$DistDir = "dist",
    [string]$NotesFile = "",
    [switch]$SkipBuild,
    [switch]$Publish,
    [switch]$PublishNow
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = (Get-Item "$PSScriptRoot\..").FullName
Set-Location $repoRoot

# 1. The version must already be bumped with scripts/bump-version.ps1.
$versionFile = Join-Path $repoRoot "plugins\playtape-core\playtape-version.cmake"
$versionText = Get-Content -LiteralPath $versionFile -Raw
$major = [regex]::Match($versionText, 'PLAYTAPE_VERSION_MAJOR\s+(\d+)').Groups[1].Value
$minor = [regex]::Match($versionText, 'PLAYTAPE_VERSION_MINOR\s+(\d+)').Groups[1].Value
$patch = [regex]::Match($versionText, 'PLAYTAPE_VERSION_PATCH\s+(\d+)').Groups[1].Value
$cmakeVersion = "$major.$minor.$patch"
if ($cmakeVersion -ne $Version) {
    throw "Version mismatch: -Version $Version but playtape-version.cmake has $cmakeVersion. Run scripts/bump-version.ps1 first."
}

$distPath = Join-Path $repoRoot $DistDir
New-Item -ItemType Directory -Force -Path $distPath | Out-Null

# 2. Build and verify packages (unless the caller already did it).
if (-not $SkipBuild) {
    & (Join-Path $PSScriptRoot "package-portable.ps1") -Version $Version -OutDir $DistDir
    & (Join-Path $PSScriptRoot "build-installer.ps1") -Version $Version -OutDir $DistDir
    & (Join-Path $PSScriptRoot "verify-package.ps1") -Version $Version -DistDir $DistDir
}

$zipPath = Join-Path $distPath "PlayTape-$Version-win-x64-portable.zip"
$setupPath = Join-Path $distPath "PlayTape-Setup-$Version-win-x64.exe"
foreach ($asset in @($zipPath, $setupPath)) {
    if (-not (Test-Path -LiteralPath $asset)) {
        throw "Missing release asset: $asset (run without -SkipBuild or check the packaging scripts)."
    }
}

# 3. SHA-256 checksums for this release.
$checksumsPath = Join-Path $distPath "SHA256SUMS-$Version.txt"
$lines = foreach ($asset in @($zipPath, $setupPath)) {
    $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $asset).Hash.ToLowerInvariant()
    "$hash  $(Split-Path -Leaf $asset)"
}
$lines | Set-Content -LiteralPath $checksumsPath -Encoding ASCII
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

$releaseArgs = @(
    "release", "create", "v$Version",
    $zipPath, $setupPath, $checksumsPath,
    "--title", "PlayTape $Version",
    "--notes-file", $notesPath
)
if (-not $PublishNow) {
    $releaseArgs += "--draft"
}
& $gh.Source @releaseArgs
if ($LASTEXITCODE -ne 0) {
    throw "gh release create failed with exit code $LASTEXITCODE."
}
Write-Host "GitHub Release v$Version created." -ForegroundColor Green
