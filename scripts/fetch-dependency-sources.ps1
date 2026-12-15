<#
.SYNOPSIS
  REL-01: downloads and verifies the sources of the prebuilt GPL/LGPL/MPL libraries shipped in the installer.

.DESCRIPTION
  What is expected (names, versions, URLs, checksums) is listed in docs/playtape/release/dependency-sources.json.
  Archives are downloaded to .part files, checked, and only then renamed; a broken file is never kept.
  See scripts/dependency_sources.py.

.EXAMPLE
  .\scripts\fetch-dependency-sources.ps1
#>
[CmdletBinding()]
param([string]$OutDir = "dist\dependency-sources")

$ErrorActionPreference = "Stop"
python -I (Join-Path $PSScriptRoot "dependency_sources.py") fetch $OutDir
if ($LASTEXITCODE -ne 0) { throw "Fetching dependency sources failed." }
