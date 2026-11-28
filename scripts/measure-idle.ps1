<#
.SYNOPSIS
  Measures PlayTape start-up time and idle resource use and writes a Markdown summary.

.DESCRIPTION
  P-03: starts PlayTape (always --portable --multi, so the user's real profile is never touched),
  measures the time until the main window exists, then samples private memory, working set,
  thread/handle count and CPU use while the app sits idle (no game). The script only measures;
  it does not interpret results. The app is stopped at the end (Stop-Process), so the next
  normal start may show the "unexpected shutdown" notice.

.EXAMPLE
  .\scripts\measure-idle.ps1 -Seconds 30 -Label "after M12"
#>
[CmdletBinding()]
param(
    [string]$BinDir = (Join-Path $PSScriptRoot "..\build_x64\rundir\RelWithDebInfo\bin\64bit"),

    [ValidateRange(10, 600)]
    [int]$Seconds = 30,

    [string]$Label = "idle",

    [string]$OutputDir = (Join-Path $PSScriptRoot "..\scratch\idle")
)

$ErrorActionPreference = "Stop"
$exe = Join-Path $BinDir "PlayTape.exe"
if (-not (Test-Path $exe)) { throw "PlayTape.exe not found in $BinDir" }
if (Get-Process PlayTape -ErrorAction SilentlyContinue) { throw "PlayTape is already running; close it first." }
New-Item -ItemType Directory -Force -Path $OutputDir | Out-Null
Remove-Item Env:QT_QPA_PLATFORM -ErrorAction SilentlyContinue

$sw = [System.Diagnostics.Stopwatch]::StartNew()
$proc = Start-Process $exe -ArgumentList "--portable", "--multi" -WorkingDirectory $BinDir -PassThru
$windowMs = $null
while ($sw.Elapsed.TotalSeconds -lt 60) {
    $proc.Refresh()
    if ($proc.HasExited) { throw "PlayTape exited during start-up (code $($proc.ExitCode))." }
    if ($proc.MainWindowHandle -ne 0) { $windowMs = [int]$sw.Elapsed.TotalMilliseconds; break }
    Start-Sleep -Milliseconds 100
}
if ($null -eq $windowMs) { Stop-Process -Id $proc.Id -Force; throw "No main window after 60 s." }

# Let start-up work (scans, thumbnails) finish before sampling.
Start-Sleep -Seconds 10
$proc.Refresh()
$cpuStart = $proc.TotalProcessorTime
$samples = @()
for ($i = 0; $i -lt $Seconds; $i++) {
    Start-Sleep -Seconds 1
    $proc.Refresh()
    $samples += [pscustomobject]@{
        PrivateMB = [math]::Round($proc.PrivateMemorySize64 / 1MB, 1)
        WorkingMB = [math]::Round($proc.WorkingSet64 / 1MB, 1)
        Threads   = $proc.Threads.Count
        Handles   = $proc.HandleCount
    }
}
$proc.Refresh()
$cpuSeconds = ($proc.TotalProcessorTime - $cpuStart).TotalSeconds
$cores = [Environment]::ProcessorCount
$cpuPercent = [math]::Round(100.0 * $cpuSeconds / ($Seconds * $cores), 2)
Stop-Process -Id $proc.Id -Force

$priv = $samples | Measure-Object PrivateMB -Average -Maximum
$work = $samples | Measure-Object WorkingMB -Average -Maximum
$thr = $samples | Measure-Object Threads -Average -Maximum
$stamp = Get-Date -Format "yyyy-MM-dd_HH-mm-ss"
$md = Join-Path $OutputDir "idle_$stamp.md"
@"
# PlayTape idle measurement — $Label

- Date: $(Get-Date -Format "yyyy-MM-dd HH:mm")
- Machine: $env:COMPUTERNAME, $cores logical CPUs
- Start-up to main window: **$windowMs ms**
- Sampling: $Seconds s, starting 10 s after the window appeared (no game running)

| Metric | Average | Max |
|---|---|---|
| Private memory (MB) | $([math]::Round($priv.Average,1)) | $($priv.Maximum) |
| Working set (MB) | $([math]::Round($work.Average,1)) | $($work.Maximum) |
| Threads | $([math]::Round($thr.Average,1)) | $($thr.Maximum) |
| CPU (% of all cores) | $cpuPercent | — |
"@ | Set-Content -Path $md -Encoding utf8

Get-Content $md
