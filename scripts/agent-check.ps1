# One command for agents and humans: full build, PlayTape tests, logic tests, locale checks.
# Prints a short summary and exits 0 only when everything is green. Use before every merge.
#
#   .\scripts\agent-check.ps1               # build + all checks
#   .\scripts\agent-check.ps1 -Tour         # + --ui-tour screenshots into scratch\ui-tour
#
# Logs: scratch\agent-check\*.log (scratch/ is git-ignored).
param([switch]$Tour)

$ErrorActionPreference = "Continue"
$root = Resolve-Path (Join-Path $PSScriptRoot "..")
$logs = Join-Path $root "scratch\agent-check"
New-Item -ItemType Directory -Force $logs | Out-Null
Set-Location $root
$fail = $false

# Never test against a running instance (it locks DLLs and the portable config).
Get-Process PlayTape -ErrorAction SilentlyContinue | Stop-Process -Force

# 1. Full build. MSB4018 under --parallel is a known flake: retry serially once.
cmake --build --preset windows-x64 --parallel 8 *> "$logs\build.log"
if ($LASTEXITCODE -ne 0) { cmake --build --preset windows-x64 *> "$logs\build.log" }
if ($LASTEXITCODE -ne 0) { $fail = $true; "BUILD: FAIL (see $logs\build.log)"; Select-String -Path "$logs\build.log" -Pattern "error C|error LNK" | Select-Object -First 10 | ForEach-Object { $_.Line } }
else { "BUILD: OK" }

# 2. PlayTape tests (headless).
cmake --build --preset windows-x64 --target test-playtape-core *> "$logs\build-tests.log"
$bin = Join-Path $root "build_x64\rundir\RelWithDebInfo\bin\64bit"
$env:PATH = "$bin;$env:PATH"
$env:QT_QPA_PLATFORM = "minimal"
& (Join-Path $root "build_x64\plugins\playtape-core\RelWithDebInfo\test-playtape-core.exe") *> "$logs\tests.log"
$code = $LASTEXITCODE
Remove-Item Env:QT_QPA_PLATFORM -ErrorAction SilentlyContinue   # leaking it makes the app windowless
if ($code -ne 0) { $fail = $true; "TESTS: FAIL"; Select-String -Path "$logs\tests.log" -Pattern "FAIL" | Select-Object -First 10 | ForEach-Object { $_.Line } }
else { "TESTS: OK (" + (Select-String -Path "$logs\tests.log" -Pattern "failures" | Select-Object -Last 1).Line + ")" }

# 3. Pure logic library (also runs on Linux CI).
$lb = Join-Path $root "scratch\build-logic"
cmake -S plugins/playtape-core/logic -B $lb *> "$logs\logic.log"
cmake --build $lb --config Debug *>> "$logs\logic.log"
ctest --test-dir $lb -C Debug --output-on-failure *>> "$logs\logic.log"
if ($LASTEXITCODE -ne 0) { $fail = $true; "LOGIC: FAIL (see $logs\logic.log)" } else { "LOGIC: OK" }

# 4. Locale: every key in EN+PL, no hardcoded Polish (I-01).
python scripts/check-locale.py --strict *> "$logs\locale.log"
if ($LASTEXITCODE -ne 0) { $fail = $true; "LOCALE: FAIL (see $logs\locale.log)" } else { "LOCALE: OK" }
$ui = (python scripts/check-ui-literals.py | Select-Object -Last 1)
"UI LITERALS (report only, was 36): $ui"

# 5. Optional screenshots of every view and dialog, then a clean exit (T-06, UX-14a).
if ($Tour) {
    $out = Join-Path $root "scratch\ui-tour"
    Remove-Item -Recurse -Force $out -ErrorAction SilentlyContinue
    $p = Start-Process (Join-Path $bin "PlayTape.exe") -ArgumentList "--portable", "--multi", "--ui-tour", $out -WorkingDirectory $bin -PassThru
    $windowReport = Join-Path $out 'window_geometry.txt'
    if ($p.WaitForExit(180000) -and $p.ExitCode -eq 0) {
        if ((Test-Path -LiteralPath $windowReport) -and (Select-String -LiteralPath $windowReport -Pattern '^result=PASS$' -Quiet)) {
            "TOUR: OK -> $out (" + (Get-ChildItem $out -Filter *.png).Count + " png, maximize/restore PASS)"
        }
        else { $fail = $true; "TOUR: FAIL (window geometry, see $windowReport)" }
    }
    else { $fail = $true; "TOUR: FAIL (timeout or exit code)" }
}

if ($fail) { "RESULT: RED - do not merge"; exit 1 }
"RESULT: GREEN"
exit 0
