# E-03: bump the PlayTape version everywhere from one command.
#   .\scripts\bump-version.ps1 -Version 0.19.0 -Suffix m6
# Updates plugins/playtape-core/playtape-version.cmake (the single source used by the plugin,
# playtape_version.hpp and obs.rc), installer/playtape_setup.iss and the -Version defaults of
# the packaging scripts. Reconfigure CMake afterwards. Add the version to docs/playtape/STATUS.md.
param(
    [Parameter(Mandatory = $true)]
    [ValidatePattern('^\d+\.\d+\.\d+$')]
    [string]$Version,
    [ValidatePattern('^([0-9A-Za-z-]+(\.[0-9A-Za-z-]+)*)?$')]
    [string]$Suffix = ""
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$parts = $Version.Split('.')
$packageVersion = if ($Suffix) { "$Version-$Suffix" } else { $Version }

function Update-File([string]$Path, [scriptblock]$Transform) {
    $full = Join-Path $root $Path
    $text = [IO.File]::ReadAllText($full)
    $new = & $Transform $text
    if ($new -ne $text) {
        [IO.File]::WriteAllText($full, $new, (New-Object Text.UTF8Encoding($false)))
        Write-Host "updated $Path"
    } else {
        Write-Host "unchanged $Path"
    }
}

Update-File "plugins/playtape-core/playtape-version.cmake" {
    param($t)
    $t = $t -replace 'set\(PLAYTAPE_VERSION_MAJOR \d+\)', "set(PLAYTAPE_VERSION_MAJOR $($parts[0]))"
    $t = $t -replace 'set\(PLAYTAPE_VERSION_MINOR \d+\)', "set(PLAYTAPE_VERSION_MINOR $($parts[1]))"
    $t = $t -replace 'set\(PLAYTAPE_VERSION_PATCH \d+\)', "set(PLAYTAPE_VERSION_PATCH $($parts[2]))"
    $t -replace 'set\(PLAYTAPE_VERSION_SUFFIX "[^"]*"\)', "set(PLAYTAPE_VERSION_SUFFIX `"$Suffix`")"
}

Update-File "installer/playtape_setup.iss" {
    param($t)
    $t -replace '#define MyAppVersion "[^"]*"', "#define MyAppVersion `"$packageVersion`""
}

foreach ($script in @("scripts/package-portable.ps1", "scripts/package-symbols.ps1", "scripts/build-installer.ps1", "scripts/verify-package.ps1")) {
    Update-File $script {
        param($t)
        $t -replace '\[string\]\$Version = "[^"]*"', "[string]`$Version = `"$packageVersion`""
    }
}

Write-Host "Done. Run: cmake --preset windows-x64"
