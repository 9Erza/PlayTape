# One command for agents and humans: full build, PlayTape tests, logic tests, locale checks.
# Prints a short summary and exits 0 only when everything is green. Use before every merge.
#
#   .\scripts\agent-check.ps1               # build + all checks
#   .\scripts\agent-check.ps1 -TourOffscreen        # + --ui-tour screenshots, no windows (default for UI work)
#   .\scripts\agent-check.ps1 -Tour -AllowWindows   # + the full tour with real windows
#   .\scripts\agent-check.ps1 -Jobs 4       # fewer parallel compiler jobs
#
# DEV-03: the owner may be gaming on this PC. The check runs at BelowNormal priority (child
# processes inherit it), uses half of the cores by default, only stops PlayTape.exe started
# from build_x64, and the tour (which opens windows on the desktop) needs -AllowWindows.
#
# Logs: scratch\agent-check\*.log (scratch/ is git-ignored).
param([switch]$Tour, [switch]$AllowWindows, [switch]$TourOffscreen, [int]$Jobs = 0)

$ErrorActionPreference = "Continue"
$root = Resolve-Path (Join-Path $PSScriptRoot "..")
$logs = Join-Path $root "scratch\agent-check"
New-Item -ItemType Directory -Force $logs | Out-Null
Set-Location $root
$fail = $false
$bin = Join-Path $root "build_x64\rundir\RelWithDebInfo\bin\64bit"

# DEV-03: never compete with a game for CPU. Children (cmake, MSBuild, cl, tests) inherit this class.
try { (Get-Process -Id $PID).PriorityClass = [System.Diagnostics.ProcessPriorityClass]::BelowNormal }
catch { "NOTE: could not lower the process priority" }
if ($Jobs -le 0) { $Jobs = [Math]::Max(1, [int][Math]::Floor([Environment]::ProcessorCount / 2)) }

# Never test against a running dev instance (it locks DLLs and the portable config).
# DEV-03: only stop PlayTape started from this build tree; the owner's installed copy keeps recording.
$binPrefix = $bin.TrimEnd('\') + '\'
foreach ($p in @(Get-Process PlayTape -ErrorAction SilentlyContinue)) {
    $exe = $null
    try { $exe = $p.Path } catch { }
    if ($exe -and $exe.StartsWith($binPrefix, [System.StringComparison]::OrdinalIgnoreCase)) {
        Stop-Process -Id $p.Id -Force
    }
    else { "NOTE: PlayTape outside build_x64 is running (pid $($p.Id)); left alone" }
}

# DEV-06: a plain PowerShell (not a VS developer prompt) has no cmake on PATH. Use the one bundled
# with Visual Studio / Build Tools. Without cmake nothing is rebuilt, so stop instead of testing
# stale binaries (before DEV-06 the script printed TESTS: OK / LOGIC: OK in that case).
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    $candidates = @()
    if (Test-Path $vswhere) {
        $candidates += @(& $vswhere -latest -prerelease -products * -property installationPath) |
            ForEach-Object { Join-Path $_ "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin" }
    }
    $candidates += Join-Path $env:ProgramFiles "CMake\bin"
    $cmakeDir = $candidates | Where-Object { $_ -and (Test-Path (Join-Path $_ "cmake.exe")) } | Select-Object -First 1
    if (-not $cmakeDir) { "CMAKE: not found (PATH, Visual Studio, Program Files)"; "RESULT: RED - do not merge"; exit 1 }
    $env:PATH = "$cmakeDir;$env:PATH"
    "NOTE: using $cmakeDir\cmake.exe"
}

# 1. Full build. MSB4018 under --parallel is a known flake: retry serially once.
cmake --build --preset windows-x64 --parallel $Jobs *> "$logs\build.log"
if ($LASTEXITCODE -ne 0) { cmake --build --preset windows-x64 *> "$logs\build.log" }
if ($LASTEXITCODE -ne 0) { $fail = $true; "BUILD: FAIL (see $logs\build.log)"; Select-String -Path "$logs\build.log" -Pattern "error C|error LNK" | Select-Object -First 10 | ForEach-Object { $_.Line } }
else { "BUILD: OK" }

# 2. PlayTape tests (headless).
cmake --build --preset windows-x64 --target test-playtape-core --parallel $Jobs *> "$logs\build-tests.log"
if ($LASTEXITCODE -ne 0) { $fail = $true; "TESTS: FAIL (test build, see $logs\build-tests.log)" }
else {
    $env:PATH = "$bin;$env:PATH"
    $env:QT_QPA_PLATFORM = "minimal:enable_fonts"
    & (Join-Path $root "build_x64\plugins\playtape-core\RelWithDebInfo\test-playtape-core.exe") *> "$logs\tests.log"
    $code = $LASTEXITCODE
    Remove-Item Env:QT_QPA_PLATFORM -ErrorAction SilentlyContinue   # leaking it makes the app windowless
    if ($code -ne 0) { $fail = $true; "TESTS: FAIL"; Select-String -Path "$logs\tests.log" -Pattern "FAIL" | Select-Object -First 10 | ForEach-Object { $_.Line } }
    else { "TESTS: OK (" + (Select-String -Path "$logs\tests.log" -Pattern "failures" | Select-Object -Last 1).Line + ")" }
}

# 3. Pure logic library (also runs on Linux CI). Every step must succeed, not only ctest.
$lb = Join-Path $root "scratch\build-logic"
$logicOk = $true
cmake -S plugins/playtape-core/logic -B $lb *> "$logs\logic.log"
if ($LASTEXITCODE -ne 0) { $logicOk = $false }
if ($logicOk) { cmake --build $lb --config Debug *>> "$logs\logic.log"; if ($LASTEXITCODE -ne 0) { $logicOk = $false } }
if ($logicOk) { ctest --test-dir $lb -C Debug --output-on-failure *>> "$logs\logic.log"; if ($LASTEXITCODE -ne 0) { $logicOk = $false } }
if (-not $logicOk) { $fail = $true; "LOGIC: FAIL (see $logs\logic.log)" } else { "LOGIC: OK" }

# 4. Locale: every key in EN+PL, no hardcoded Polish (I-01).
python scripts/check-locale.py --strict *> "$logs\locale.log"
if ($LASTEXITCODE -ne 0) { $fail = $true; "LOCALE: FAIL (see $logs\locale.log)" } else { "LOCALE: OK" }
# REL-18: release tooling that decides what may be published.
python -I scripts/test_dependency_sources.py *> "$logs\release-tools.log"
$releaseToolsFailed = $LASTEXITCODE -ne 0
python -I scripts/test_check_injection.py *>> "$logs\release-tools.log"
$releaseToolsFailed = $releaseToolsFailed -or $LASTEXITCODE -ne 0
# The build output must not contain Game Capture or anything that injects or hooks.
if (Test-Path "build_x64\rundir\RelWithDebInfo") {
    python -I scripts/check_injection.py build_x64\rundir\RelWithDebInfo *>> "$logs\release-tools.log"
    $releaseToolsFailed = $releaseToolsFailed -or $LASTEXITCODE -ne 0
}
if ($releaseToolsFailed) { $fail = $true; "RELEASE TOOLS: FAIL (see $logs\release-tools.log)" } else { "RELEASE TOOLS: OK" }
# UI-03a: the number of inline styles may only go down (scripts\ui-styles-limits.json).
function Test-UiStyles {
    python scripts/check-ui-styles.py *> "$logs\ui-styles.log"
    if ($LASTEXITCODE -eq 0) { "UI STYLES: OK ($(Get-Content "$logs\ui-styles.log" | Select-String '^total'))"; return }
    $script:fail = $true
    "UI STYLES: FAIL, more inline styles than scripts\ui-styles-limits.json allows (see $logs\ui-styles.log)"
}

$ui = (python scripts/check-ui-literals.py | Select-Object -Last 1)
"UI LITERALS (report only, was 36): $ui"
Test-UiStyles

# 5. Optional screenshots of every view and dialog, then a clean exit (T-06, UX-14a).
#    -TourOffscreen (DEV-04): Qt "minimal" platform with real fonts, so nothing appears on the
#    desktop; window geometry and the OBS preview are reported as SKIPPED.
function Invoke-UiTour([bool]$Windowless) {
    $out = Join-Path $root "scratch\ui-tour"
    Remove-Item -Recurse -Force $out -ErrorAction SilentlyContinue
    if ($Windowless) { $env:QT_QPA_PLATFORM = "minimal:enable_fonts" }
    $p = Start-Process (Join-Path $bin "PlayTape.exe") -ArgumentList "--portable", "--multi", "--ui-tour", "`"$out`"" -WorkingDirectory $bin -PassThru
    Remove-Item Env:QT_QPA_PLATFORM -ErrorAction SilentlyContinue
    $null = $p.Handle   # without a cached handle ExitCode can come back empty
    if (-not $p.WaitForExit(180000)) {
        Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
        $script:fail = $true; return "TOUR: FAIL (timeout)"
    }
    if ($p.ExitCode -ne 0) { $script:fail = $true; return "TOUR: FAIL (exit code $($p.ExitCode))" }
    $windowReport = Join-Path $out 'window_geometry.txt'
    $expected = if ($Windowless) { '^result=SKIPPED$' } else { '^result=PASS$' }
    $png = @(Get-ChildItem $out -Filter *.png -ErrorAction SilentlyContinue).Count
    if ($png -eq 0 -or -not (Test-Path -LiteralPath $windowReport) -or
        -not (Select-String -LiteralPath $windowReport -Pattern $expected -Quiet)) {
        $script:fail = $true; return "TOUR: FAIL ($png png, see $windowReport)"
    }
    $note = if ($Windowless) { "offscreen; window geometry and OBS preview SKIPPED" } else { "maximize/restore PASS" }
    "TOUR: OK -> $out ($png png, $note)"
}
if ($Tour -and -not $AllowWindows) {
    "TOUR: SKIPPED (opens windows on the desktop; use -TourOffscreen while the owner is playing)"
}
elseif ($Tour) { Invoke-UiTour $false }
elseif ($TourOffscreen) { Invoke-UiTour $true }

if ($fail) { "RESULT: RED - do not merge"; exit 1 }
"RESULT: GREEN"
exit 0
