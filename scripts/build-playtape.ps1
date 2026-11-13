<#
.SYNOPSIS
    Builds the complete PlayTape application and all core modules using CMake.
.PARAMETER Config
    CMake build configuration (default: RelWithDebInfo).
.PARAMETER BuildDir
    Build directory name (default: build_x64).
.PARAMETER Parallel
    Number of parallel compilation jobs (default: 8).
.PARAMETER Clean
    If set, cleans build targets prior to compilation.
#>
[CmdletBinding()]
param(
    [string]$Config = "RelWithDebInfo",
    [string]$BuildDir = "build_x64",
    [int]$Parallel = 8,
    [switch]$Clean
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$repoRoot = (Get-Item "$PSScriptRoot\..").FullName
Set-Location $repoRoot

Write-Host "=== PlayTape Build Automation ===" -ForegroundColor Cyan
Write-Host "Repository: $repoRoot"
Write-Host "Configuration: $Config"
Write-Host "Build Directory: $BuildDir"
Write-Host "Parallel Jobs: $Parallel"

if ($Clean) {
    Write-Host "Cleaning existing build artifacts for configuration $Config..." -ForegroundColor Yellow
    cmake --build $BuildDir --config $Config --target clean
}

Write-Host "Invoking CMake build..." -ForegroundColor Cyan
cmake --build $BuildDir --config $Config --parallel $Parallel
if ($LASTEXITCODE -ne 0) {
    Write-Error "CMake compilation failed with exit code $LASTEXITCODE"
    exit $LASTEXITCODE
}

$playtapeExe = Join-Path $repoRoot "$BuildDir\rundir\$Config\bin\64bit\PlayTape.exe"
if (-not (Test-Path $playtapeExe)) {
    Write-Error "Expected PlayTape executable not found at $playtapeExe"
    exit 1
}

$versionInfo = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($playtapeExe)
Write-Host "Build verification PASSED:" -ForegroundColor Green
Write-Host "  Binary:          $playtapeExe"
Write-Host "  ProductName:     $($versionInfo.ProductName)"
Write-Host "  ProductVersion:  $($versionInfo.ProductVersion)"
Write-Host "  FileDescription: $($versionInfo.FileDescription)"
Write-Host "  CompanyName:     $($versionInfo.CompanyName)"
Write-Host "=== Build Completed Successfully ===" -ForegroundColor Green
exit 0
