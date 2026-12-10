<#
.SYNOPSIS
    Archives all matching Windows debug symbols (*.pdb) into a dedicated symbols ZIP package.
.PARAMETER BuildDir
    Directory containing compiled build artifacts (default: build_x64).
.PARAMETER OutDir
    Output directory for the symbols ZIP (default: dist).
.PARAMETER Version
    Product release version string (default: 0.11.0).
#>
[CmdletBinding()]
param(
    [string]$BuildDir = "build_x64",
    [string]$OutDir = "dist",
    [string]$Version = "0.20.0-alpha.1"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = (Get-Item "$PSScriptRoot\..").FullName
$buildFullPath = Join-Path $repoRoot $BuildDir
$outFullPath = Join-Path $repoRoot $OutDir
$symbolsZip = Join-Path $outFullPath "PlayTape-$Version-win-x64-symbols.zip"

Write-Host "=== PlayTape Debug Symbols Packaging ===" -ForegroundColor Cyan
Write-Host "Build Directory:  $buildFullPath"
Write-Host "Output Directory: $outFullPath"
Write-Host "Version:          $Version"

if (-not (Test-Path $buildFullPath)) {
    throw "Build directory does not exist: $buildFullPath"
}

if (-not (Test-Path $outFullPath)) {
    New-Item -ItemType Directory -Path $outFullPath -Force | Out-Null
}

$stagingSymbols = Join-Path $outFullPath "symbols_staging"
if (Test-Path $stagingSymbols) {
    Remove-Item -Path $stagingSymbols -Recurse -Force
}
New-Item -ItemType Directory -Path $stagingSymbols -Force | Out-Null

Write-Host "Collecting matching *.pdb files..." -ForegroundColor Gray
$pdbs = Get-ChildItem -Path $buildFullPath -Filter "*.pdb" -Recurse | Where-Object {
    $_.FullName -notmatch "\\CMakeFiles\\" -and
    $_.FullName -notmatch "\\symbols_staging\\" -and
    $_.FullName -notmatch "\\dist\\"
}

$count = @($pdbs).Count
Write-Host "Found $count PDB symbol files." -ForegroundColor Gray

foreach ($pdb in $pdbs) {
    # Keep flat or shallow name to avoid deep nesting
    $destFile = Join-Path $stagingSymbols $pdb.Name
    Copy-Item -Path $pdb.FullName -Destination $destFile -Force
}

if (Test-Path $symbolsZip) {
    Remove-Item -Path $symbolsZip -Force
}

Write-Host "Creating symbols archive: $symbolsZip..." -ForegroundColor Yellow
Compress-Archive -Path "$stagingSymbols\*" -DestinationPath $symbolsZip -CompressionLevel Optimal

if (Test-Path $stagingSymbols) {
    Remove-Item -Path $stagingSymbols -Recurse -Force
}

$zipSizeMb = [math]::Round((Get-Item $symbolsZip).Length / 1MB, 2)
Write-Host "Debug symbols package created: $symbolsZip ($zipSizeMb MB)" -ForegroundColor Green
