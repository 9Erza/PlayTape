<#
.SYNOPSIS
  Measures game frame pacing with PresentMon and writes a CSV + Markdown summary.

.DESCRIPTION
  P-01a: the script only measures; it does not interpret or fabricate results.
  PresentMon is NOT downloaded automatically (privacy/offline rule). Pass its path.
  Works with PresentMon 1.x CSV columns (msBetweenPresents) and 2.x (msBetweenPresents).

.EXAMPLE
  .\scripts\measure-fps.ps1 -PresentMonPath C:\Tools\PresentMon\PresentMon.exe `
      -ProcessName cs2.exe -Seconds 60 -Label "PlayTape buffer AV1"
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$PresentMonPath,

    [Parameter(Mandatory = $true)]
    [string]$ProcessName,

    [ValidateRange(10, 600)]
    [int]$Seconds = 60,

    [string]$Label = "measurement",

    [string]$OutputDir = ".\scratch\fps"
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path -LiteralPath $PresentMonPath)) {
    throw "PresentMon not found: $PresentMonPath"
}
if ($ProcessName -notmatch '\.exe$') {
    $ProcessName += '.exe'
}

New-Item -ItemType Directory -Force -Path $OutputDir | Out-Null
$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
$safeLabel = ($Label -replace '[^A-Za-z0-9._-]+', '_')
$csvPath = Join-Path $OutputDir "$stamp-$safeLabel.csv"
$summaryPath = Join-Path $OutputDir "$stamp-$safeLabel.md"

Write-Host "PresentMon: $PresentMonPath"
Write-Host "Process:    $ProcessName"
Write-Host "Duration:   $Seconds s"
Write-Host "CSV:        $csvPath"

$arguments = @(
    "-process_name", $ProcessName,
    "-output_file", $csvPath,
    "-stop_existing_session",
    "-terminate_on_proc_exit"
)

$process = Start-Process -FilePath $PresentMonPath -ArgumentList $arguments -PassThru -WindowStyle Hidden
$deadline = (Get-Date).AddSeconds($Seconds)

try {
    while (-not $process.HasExited -and (Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 250
    }
} finally {
    if (-not $process.HasExited) {
        Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
    }
}

if (-not (Test-Path -LiteralPath $csvPath)) {
    throw "PresentMon did not create a CSV. Check the PresentMon version/arguments and that '$ProcessName' was running."
}

$rows = Import-Csv -LiteralPath $csvPath
if (-not $rows -or $rows.Count -eq 0) {
    throw "PresentMon CSV is empty: $csvPath"
}

$frameColumn = $null
foreach ($candidate in @("msBetweenPresents", "MsBetweenPresents", "msBetweenDisplayChange")) {
    if ($rows[0].PSObject.Properties.Name -contains $candidate) {
        $frameColumn = $candidate
        break
    }
}
if (-not $frameColumn) {
    throw "CSV has no msBetweenPresents column. Columns: $($rows[0].PSObject.Properties.Name -join ', ')"
}

$frameTimes = New-Object System.Collections.Generic.List[double]
$firstTime = $null
$lastTime = $null
$timeColumn = $null
foreach ($candidate in @("TimeInSeconds", "CPUStartTime", "timeInSeconds")) {
    if ($rows[0].PSObject.Properties.Name -contains $candidate) {
        $timeColumn = $candidate
        break
    }
}

foreach ($row in $rows) {
    $value = 0.0
    if (-not [double]::TryParse($row.$frameColumn, [System.Globalization.NumberStyles]::Float,
            [System.Globalization.CultureInfo]::InvariantCulture, [ref]$value)) {
        continue
    }
    if ($value -le 0 -or $value -gt 1000) {
        continue
    }
    $frameTimes.Add($value)

    if ($timeColumn) {
        $t = 0.0
        if ([double]::TryParse($row.$timeColumn, [System.Globalization.NumberStyles]::Float,
                [System.Globalization.CultureInfo]::InvariantCulture, [ref]$t)) {
            if ($null -eq $firstTime -or $t -lt $firstTime) { $firstTime = $t }
            if ($null -eq $lastTime -or $t -gt $lastTime) { $lastTime = $t }
        }
    }
}

if ($frameTimes.Count -lt 10) {
    throw "Not enough valid frames in CSV ($($frameTimes.Count))."
}

$sorted = $frameTimes | Sort-Object
function Get-Percentile([double[]]$values, [double]$percentile) {
    $index = [Math]::Ceiling($percentile * $values.Count) - 1
    if ($index -lt 0) { $index = 0 }
    if ($index -ge $values.Count) { $index = $values.Count - 1 }
    return $values[$index]
}

$avgFrameMs = ($frameTimes | Measure-Object -Average).Average
$p99FrameMs = Get-Percentile $sorted 0.99
$p01FrameMs = Get-Percentile $sorted 0.01
$onePercentLowFps = 1000.0 / $p99FrameMs
$avgFps = 1000.0 / $avgFrameMs
$measuredSeconds = if ($null -ne $firstTime -and $null -ne $lastTime) { $lastTime - $firstTime } else { $null }

$summary = @()
$summary += "# PresentMon measurement — $Label"
$summary += ""
$summary += "| Metric | Value |"
$summary += "|---|---|"
$summary += "| Process | ``$ProcessName`` |"
$summary += "| Frames | $($frameTimes.Count) |"
if ($null -ne $measuredSeconds) {
    $summary += "| Measured time | $([Math]::Round($measuredSeconds, 2)) s |"
}
$summary += "| Average FPS | $([Math]::Round($avgFps, 1)) |"
$summary += "| 1% low FPS | $([Math]::Round($onePercentLowFps, 1)) |"
$summary += "| Average frametime | $([Math]::Round($avgFrameMs, 2)) ms |"
$summary += "| p99 frametime | $([Math]::Round($p99FrameMs, 2)) ms |"
$summary += "| best 1% frametime | $([Math]::Round($p01FrameMs, 2)) ms |"
$summary += ""
$summary += "CSV: ``$csvPath``"
$summary += ""
$summary += "_Generated by scripts/measure-fps.ps1. Raw PresentMon data only; no interpretation._"

$summary | Set-Content -LiteralPath $summaryPath -Encoding UTF8
$summary -join "`n" | Write-Host
Write-Host ""
Write-Host "Summary: $summaryPath"
