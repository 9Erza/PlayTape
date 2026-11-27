# Requires a build configured with -DPLAYTAPE_DEV_TOOLS=ON (U-03); release builds ignore --capture-suite.
#   cmake --preset windows-x64 -DPLAYTAPE_DEV_TOOLS=ON
param(
    [string]$OutputDir = "C:\1_eryk_prywatne\Projekty\PlayTape-OBS\docs\images",
    [int]$TimeoutSeconds = 90
)

$exePath = "C:\1_eryk_prywatne\Projekty\PlayTape-OBS\build_x64\rundir\RelWithDebInfo\bin\64bit\PlayTape.exe"
$workingDir = "C:\1_eryk_prywatne\Projekty\PlayTape-OBS\build_x64\rundir\RelWithDebInfo\bin\64bit"
$stdoutLog = "C:\1_eryk_prywatne\Projekty\PlayTape-OBS\docs\images\capture_suite_stdout.log"
$stderrLog = "C:\1_eryk_prywatne\Projekty\PlayTape-OBS\docs\images\capture_suite_stderr.log"

Write-Host "=================================================================="
Write-Host "PLAYTAPE M4-F.3 SUPERVISED CAPTURE-SUITE RUNNER"
Write-Host "Executable : $exePath"
Write-Host "Output Dir : $OutputDir"
Write-Host "Timeout    : $TimeoutSeconds seconds"
Write-Host "=================================================================="

# Ensure output directory exists
if (-not (Test-Path $OutputDir)) {
    New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null
}

# Remove existing logs
Remove-Item -Path $stdoutLog, $stderrLog -Force -ErrorAction SilentlyContinue

$psi = New-Object System.Diagnostics.ProcessStartInfo
$psi.FileName = $exePath
$psi.Arguments = "--capture-suite `"$OutputDir`""
$psi.WorkingDirectory = $workingDir
$psi.UseShellExecute = $false
$psi.RedirectStandardOutput = $true
$psi.RedirectStandardError = $true
$psi.CreateNoWindow = $true

$proc = New-Object System.Diagnostics.Process
$proc.StartInfo = $psi

$outBuilder = New-Object System.Text.StringBuilder
$errBuilder = New-Object System.Text.StringBuilder

$outHandler = {
    param($sender, $e)
    if ($e.Data -ne $null) {
        [System.Console]::WriteLine($e.Data)
        [void]$Event.MessageData.AppendLine($e.Data)
    }
}
$errHandler = {
    param($sender, $e)
    if ($e.Data -ne $null) {
        [System.Console]::Error.WriteLine($e.Data)
        [void]$Event.MessageData.AppendLine($e.Data)
    }
}

$outEvent = Register-ObjectEvent -InputObject $proc -EventName "OutputDataReceived" -Action $outHandler -MessageData $outBuilder
$errEvent = Register-ObjectEvent -InputObject $proc -EventName "ErrorDataReceived" -Action $errHandler -MessageData $errBuilder

$sw = [System.Diagnostics.Stopwatch]::StartNew()
Write-Host "Starting PlayTape.exe..."
[void]$proc.Start()
$proc.BeginOutputReadLine()
$proc.BeginErrorReadLine()

$finished = $proc.WaitForExit($TimeoutSeconds * 1000)
$sw.Stop()

# Unregister events
Unregister-Event -SourceIdentifier $outEvent.Name -ErrorAction SilentlyContinue
Unregister-Event -SourceIdentifier $errEvent.Name -ErrorAction SilentlyContinue

# Save stdout / stderr logs
[System.IO.File]::WriteAllText($stdoutLog, $outBuilder.ToString())
[System.IO.File]::WriteAllText($stderrLog, $errBuilder.ToString())

if (-not $finished) {
    Write-Host "`n[FATAL RUNNER TIMEOUT] Process timed out after $($sw.ElapsedMilliseconds) ms!" -ForegroundColor Red
    $proc.Kill()
    $proc.WaitForExit(5000)
    Write-Host "Process forcefully killed. Runner Exit Code: 124"
    exit 124
}

$exitCode = $proc.ExitCode
Write-Host "`nProcess finished naturally in $($sw.ElapsedMilliseconds) ms."
Write-Host "Exit Code: $exitCode"

if ($exitCode -eq 0) {
    Write-Host "SUCCESS: Capture suite finished cleanly with exit code 0." -ForegroundColor Green
    exit 0
} else {
    Write-Host "FAILED: Capture suite exited with non-zero exit code: $exitCode" -ForegroundColor Red
    exit $exitCode
}
