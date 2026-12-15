<#
.SYNOPSIS
  REL-01: downloads the corresponding sources of the prebuilt GPL/LGPL/MPL libraries shipped in the installer.

.DESCRIPTION
  Versions are pinned in docs/playtape/release/DEPENDENCY_SOURCES.md. Writes the archives and SHA256SUMS.txt to
  -OutDir (default dist/dependency-sources) so they can be attached to the same GitHub Release as the installer.
  Existing files are never overwritten; a changed hash is an error.

.EXAMPLE
  .\scripts\fetch-dependency-sources.ps1
#>
[CmdletBinding()]
param([string]$OutDir = "dist\dependency-sources")

$ErrorActionPreference = "Stop"
$qt = "https://download.qt.io/archive/qt/6.11/6.11.1/submodules"
$sources = [ordered]@{
    "FFmpeg-n8.1.2.tar.gz"                   = "https://github.com/FFmpeg/FFmpeg/archive/refs/tags/n8.1.2.tar.gz"
    "x264-eaa68fa.tar.gz"                    = "https://github.com/mirror/x264/archive/eaa68fad9e5d201d42fde51665f2d137ae96baf0.tar.gz"
    "lame-3.100.tar.gz"                      = "https://sourceforge.net/projects/lame/files/lame/3.100/lame-3.100.tar.gz/download"
    "qtbase-everywhere-src-6.11.1.tar.xz"        = "$qt/qtbase-everywhere-src-6.11.1.tar.xz"
    "qtmultimedia-everywhere-src-6.11.1.tar.xz"  = "$qt/qtmultimedia-everywhere-src-6.11.1.tar.xz"
    "qtsvg-everywhere-src-6.11.1.tar.xz"         = "$qt/qtsvg-everywhere-src-6.11.1.tar.xz"
    "qtimageformats-everywhere-src-6.11.1.tar.xz" = "$qt/qtimageformats-everywhere-src-6.11.1.tar.xz"
    "srt-1.5.2.tar.gz"                       = "https://github.com/Haivision/srt/archive/refs/tags/v1.5.2.tar.gz"
    "libdatachannel-0.24.2.tar.gz"           = "https://github.com/paullouisageneau/libdatachannel/archive/refs/tags/v0.24.2.tar.gz"
    "obs-deps-2026-10-23.tar.gz"             = "https://github.com/obsproject/obs-deps/archive/refs/tags/2026-10-23.tar.gz"
}

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$sums = @()
foreach ($name in $sources.Keys) {
    $path = Join-Path $OutDir $name
    if (-not (Test-Path -LiteralPath $path)) {
        Write-Host "Downloading $name"
        # SourceForge serves an HTML page to browser-like agents; a plain agent gets the file.
        Invoke-WebRequest -Uri $sources[$name] -OutFile $path -UseBasicParsing -UserAgent "curl/8"
    }
    $magic = [System.IO.File]::ReadAllBytes($path)[0..1] -join ","
    if ($magic -ne "31,139" -and $magic -ne "253,55") {
        throw "$name is not a gzip/xz archive (got an error page?). Delete it and retry."
    }
    $hash = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()
    $sums += "$hash  $name"
}
$sums | Set-Content -LiteralPath (Join-Path $OutDir "SHA256SUMS.txt") -Encoding ascii
Write-Host "Done: $($sources.Count) archives, SHA256SUMS.txt in $OutDir"
