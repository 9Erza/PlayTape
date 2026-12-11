# AGENTS.md — instructions for AI coding agents

This file is the single source of truth for any agent working on this repo
(Claude Code, Codex, DeepSeek, Cursor, Copilot, …). `CLAUDE.md` only points here.
Read it fully before changing anything.

## What this repository is

**PlayTape** is a lightweight Windows 11 game recorder (replay buffer first,
clip library, simple trim/export) built as a **fork of OBS Studio**
(`obsproject/obs-studio`, base tag `33.0.1`, commit `65c320b`).
Almost everything in this tree is upstream OBS; PlayTape's own code is small (map below).

## Read in this order

| # | Document | Why | Size |
|---|---|---|---|
| 1 | `docs/playtape/STATUS.md` | Current state, what is verified, this month's log | short |
| 2 | `docs/playtape/ROADMAP.md` → current "Plan …" table | Ordered task list; pick the next task here | short |
| 3 | `docs/playtape/BACKLOG.md` → `### <task-id>` | The card for your task: files, steps, acceptance criteria. **Search for the ID, don't read the whole file** | long |
| 4 | `docs/playtape/ARCHITECTURE.md` | Code map, threads, config files, game → clip flow | short |
| 5 | `docs/playtape/DEVELOPMENT.md` | Build / test / run details (PL) | as needed |

Only when you need them: `AUDIT_2026-12-10.md` (findings `AU2-*`), `AUDIT_2026-11-27.md` (findings `R-1` …),
`MANUAL_TEST_CHECKLIST.md` (what only the owner can test), `PRODUCT_VISION.md`, `UPSTREAM_STRATEGY.md`,
`LICENSING.md`. **History** (don't read by default): `docs/playtape/archive/` — `STATUS_2026-11.md` (old log),
`ROADMAP_2026-11.md` (closed milestones M6–M12), `M1A_*.md` … `M5F_*.md`.

## Owner may be gaming on this PC (since 2026-12)

Unless the owner explicitly allows it in this session:

- never start PlayTape with a visible window, never run `-Tour` (use `-TourOffscreen`), never take desktop screenshots;
- never stop a `PlayTape.exe` that was not started from `build_x64`;
- build with low priority (`agent-check.ps1` does this).

Check UI changes with `agent-check.ps1 -TourOffscreen` (no windows; the OBS preview and native window geometry
are `SKIPPED`). If you cannot verify a UI change without windows, ship it as a PR marked **UI NOT VERIFIED** and leave it unmerged.
Prefer code, features and performance work.

## Workflow (one task = one branch = one PR)

1. `git pull`, then **`.\scripts\agent-check.ps1`** (never `-Tour` while the owner plays). It builds everything,
   runs `test-playtape-core`, the logic ctest and `check-locale.py --strict`, and prints `RESULT: GREEN`.
   Not GREEN before you start → fixing that is your first task.
2. **Pick a task:** the one the owner named; otherwise the first ⬜ row in the current ROADMAP "Plan …" table whose
   dependencies are done and whose "Gdzie" column fits your machine (Linux → logic and Python only).
   Skip 👤 (owner only) and ❓ (waits for a `DEC-*` decision — never decide those yourself; mention it in your report).
3. Open the task's card in `BACKLOG.md`; its acceptance criteria are the definition of done. If the code no longer
   matches the card, adapt and say so in the PR. Bigger than its size estimate → split (`A-01a`, `A-01b`) and ship part one.
4. Branch `agent/<id>-<slug>` (e.g. `agent/r-01-buffer-length`) unless your harness assigns one.
5. Change + test (`plugins/playtape-core/tests/`, or `logic/tests/` for pure logic) → `agent-check.ps1` GREEN.
   Run the Code Health gates (section "Code Health") before editing, after implementing, before each commit.
   UI change: `-TourOffscreen` by default and look at `scratch\ui-tour\*.png`; the full
   `-Tour -AllowWindows` only with the owner's permission.
6. In the same PR update the docs (rules below): ROADMAP row, STATUS log entry, `MANUAL_TEST_CHECKLIST.md` row
   for anything that needs a game.
7. Commit (`feat(playtape): …`, `fix(playtape): …`, `docs(playtape): …`), push, open the PR, **merge it yourself**
   (`gh pr merge <n> --repo 9Erza/PlayTape --merge`). Self-merge is allowed when the check is GREEN;
   never merge RED, never force-push `main`.
8. Found an unrelated bug? New card in `BACKLOG.md` (next free ID in that area) and a row in ROADMAP "Plan".
   Don't fix it inside another task's PR.

**PR:** include the Code Health result (scores before → after, or **NOT RUN**).
Title `fix(playtape): R-01 apply replay buffer length`. Body starts with the attribution lines your harness
requires, then: task ID + card link; what changed; **Compiled: yes/no**; tests added/changed; **manual test steps
for the owner** (from `MANUAL_TEST_CHECKLIST.md`); risks. Every `gh` command needs `--repo 9Erza/PlayTape`
(the checkout also has an upstream remote); assign `9Erza`.

**Talking to the owner:** in **Polish**; code, commits, PRs and this file in English. Report only milestones,
blockers and questions. Never claim a game/FPS/hardware test you did not run — write **NOT TESTED**.

## Keeping the docs short (DOC-01)

- `STATUS.md` stays under ~250 lines: header, "Co jest zweryfikowane" table, open issues, **this month's** log,
  version history. Log entry = one paragraph, max ~5 lines, newest first:
  `**YYYY-MM-DD · ID.** [PR #n](https://github.com/9Erza/PlayTape/pull/n): what changed. What was checked. What was not: **NOT TESTED**.`
  Update the verification table when a result changes instead of repeating it in every entry.
- First task of a new month: move the previous month's log to `docs/playtape/archive/STATUS_<yyyy>-<mm>.md`.
- `ROADMAP.md` holds only the current plan and still-open items. When a plan table is fully ✅/🧪,
  move it to `docs/playtape/archive/ROADMAP_<yyyy>-<mm>.md` and leave a link.
- ROADMAP states: ⬜ todo · ✅ done · 🧪 done, waits for owner test · 🔧 code in PR, not compiled · 👤 owner only ·
  ❓ waits for decision.
- `ARCHITECTURE.md` is the code map: add a row when you add a directory or a major service.
- Milestone-size work may get its own report `docs/playtape/<NAME>.md`; link it from STATUS.

## Code Health (CodeScene CodeHealth MCP) — mandatory

Adapted from the official CodeHealth MCP agent guidance (`docs/AGENTS-full.md` in
`codescene-oss/codehealth-mcp`). It adds to the rules in this file and replaces none of them.

- **Code Health is authoritative** for maintainability; don't guess, call the CodeHealth MCP tool.
- **Target 10.0** for new and heavily reworked PlayTape code. 9+ is not "good enough", but never
  trade correctness, tests or a small diff for a score.
- **Scope is PlayTape-authored code** (table "Where PlayTape code lives"). **Never refactor upstream OBS
  code to improve a score.** In upstream files with PlayTape hooks, judge only PlayTape's own lines.

Required gates for every change to code (C, C++, Python, PowerShell, …):

1. **Before modifying** a source file: `code_health_review` (or `code_health_score`) on it; note the score
   and the findings.
2. **After implementing:** `code_health_review` / `code_health_score` again on every changed or new file and
   compare with step 1.
3. **Before every commit** (docs-only commits included): `pre_commit_code_health_safeguard`.
4. **Before opening a PR:** `analyze_change_set` against `main`.

A regression in PlayTape code is not done: review it and refactor in small steps until health is restored.
If a finding cannot or should not be fixed (upstream file, a fix riskier than the smell), say why in the PR;
don't self-merge a real regression without the owner's explicit acceptance.

- Prioritising work: `list_technical_debt_hotspots_for_project`, `list_technical_debt_goals_for_project`
  (they need a CodeScene project that really is PlayTape), otherwise rank files with `code_health_score`.
- Why it matters: `explain_code_health`, `explain_code_health_productivity`.
- CodeScene settings and sign-in are shared by every project on this PC: **don't call** `set_config`,
  `login`, `logout` or `switch_account` unless the owner asks.
- No MCP in your environment (e.g. a cloud agent): write **Code Health: NOT RUN** in the PR.

## Where PlayTape code lives

| Path | What | Rule |
|---|---|---|
| `plugins/playtape-core/` | **All PlayTape logic and UI** (C++20, Qt 6); map in `ARCHITECTURE.md` | Put new features here |
| `plugins/playtape-core/logic/` | Pure logic without OBS/Qt/Win32; builds and tests on Linux | Parsers, math, state machines go here |
| `plugins/playtape-core/tests/` | Unit/integration tests → `test-playtape-core.exe` | Every change gets a test |
| `plugins/playtape-core/data/locale/{en-US,pl-PL}.ini` | UI strings | EN + PL for every new string |
| `frontend/` (a few files) | Minimal hooks into OBS UI (OBSApp, OBSBasic*, obs-main, branding, `PlayTape.exe` name) | Only when a plugin hook is impossible; small diffs |
| `scripts/` | Build, packaging, verification, checks | |
| `installer/playtape_setup.iss` | Inno Setup installer | |
| `docs/playtape/` | PlayTape docs (mostly Polish) | Rules above |
| `libobs*/`, `deps/`, other `plugins/` | Upstream OBS | **Do not modify** (`UPSTREAM_STRATEGY.md`) |

Everything PlayTape changed vs upstream: `git diff --stat 65c320b HEAD -- . ':!plugins/playtape-core' ':!docs'`

## Build, test, run (Windows)

Requirements: Windows 11 x64, VS 2026 / Build Tools (MSVC 19.51+), Windows SDK 10.0.26100, CMake ≥ 3.28,
Python 3.10+, Git. obs-deps, Qt 6 and CEF are downloaded by CMake into `.deps/`.

```powershell
git submodule update --init --recursive
cmake --preset windows-x64                                    # first time only
cmake --build --preset windows-x64 --target playtape-core      # fast: only PlayTape
cmake --build --preset windows-x64 --parallel 8                # full build
cmake --build --preset windows-x64 --target test-playtape-core
$env:PATH = "$PWD\build_x64\rundir\RelWithDebInfo\bin\64bit;$env:PATH"
.\build_x64\plugins\playtape-core\RelWithDebInfo\test-playtape-core.exe
# run: ALWAYS portable, never touch the user's real OBS profile in %APPDATA%
cd build_x64\rundir\RelWithDebInfo\bin\64bit; .\PlayTape.exe --portable --multi
# packaging
.\scripts\package-portable.ps1; .\scripts\build-installer.ps1; .\scripts\verify-package.ps1
```

If the local folder was renamed (e.g. `PlayTape-OBS` → `PlayTape`): delete `build_x64\CMakeCache.txt` and
`build_x64\CMakeFiles`, then run `cmake --preset windows-x64` once. Nothing in the repo depends on the folder name.

| Tool | Use |
|---|---|
| `scripts\agent-check.ps1 [-Jobs n] [-TourOffscreen \| -Tour -AllowWindows]` | Build + all checks at low priority (+ screenshots; only `-Tour` opens windows). Logs in `scratch\agent-check\` |
| `PlayTape.exe --portable --multi --ui-tour <dir>` | Screenshots of every page (1280×720, 1920×1080), wizard, toast, dialogs, then clean exit. The **only** allowed way to "see" the UI |
| `python scripts/check-locale.py --strict` | EN/PL keys complete, no duplicates, no hardcoded Polish literals (CI runs it) |
| `python scripts/check-ui-styles.py` | Ratchet on inline `setStyleSheet`, hex colors, tiny fonts in `frontend/` (limits in `scripts/ui-styles-limits.json`; style by class with `set_pt_class`, `--update` after lowering) |
| `python scripts/check-ui-literals.py` | Report of literals passed to UI calls without `tr_text` (36 known: brands, units, formats) |
| `scripts\measure-idle.ps1` | Idle CPU/RAM of the running app |
| `PT_TEST_GRAB_DIR=<dir>` | Widget tests that support it save a PNG there |

## Linux / macOS (cloud agents)

You **cannot build or run** the full project. You can build and test the logic library and run the Python checks
(CI `.github/workflows/playtape-logic.yml` does exactly this, with `-Werror` and ASan/UBSan):

```bash
cmake -S plugins/playtape-core/logic -B build-logic
cmake --build build-logic
ctest --test-dir build-logic --output-on-failure     # MSVC: add -C Debug
python scripts/check-locale.py --strict
```

For anything outside `logic/`: keep the change small, re-read your diff for compile errors (includes, signatures,
Qt/OBS API names), say **Compiled: no** in the PR and list what the owner must build/test on Windows.
Mark the ROADMAP row 🔧; a Windows agent runs `agent-check.ps1`, merges on GREEN and sets ✅/🧪.

## Known pitfalls (read before coding)

- **Threads.** `GameDiscoveryService` calls listeners from a WinEvent-hook thread and a reconciliation thread;
  OBS hotkey callbacks come from the OBS hotkey thread. Never touch Qt widgets, start `QTimer`/`QTcpServer` or call
  UI-touching OBS frontend functions there. Marshal with `core::post_to_main(...)` (`core/main_thread.hpp`).
- **Paths are UTF-8 strings, Windows APIs are not.** Never build `std::filesystem::path` from a UTF-8
  `std::string` (MSVC uses the ANSI code page). Use `to_path`/`to_utf8` (`core/path_utils.hpp`), `QString` or
  wide Win32 APIs. Test with `ąćęłńóśźż`.
- **OBS config files.** `obs_frontend_get_profile_config()` (basic.ini: output, video),
  `obs_frontend_get_user_config()` (user.ini) and `App()->GetAppConfig()` (global.ini) are different files.
  Check which one OBS reads for a key before writing it.
- **Don't silently overwrite the user's OBS settings** (resolution, FPS, encoder, rate control). Set defaults once;
  change values only on explicit user action.
- **Replay buffer length** lives in OBS (`SimpleOutput/RecRBTime`, `AdvOut/RecRBTime`), not only in `Config`.
- **UI strings:** `tr_text("PlayTape.Area.Key", ...)` (frontend) or `core_text(...)`/`core_text_arg(...)`
  (`core/core_text.hpp`); key in both `.ini` files. Mark persisted identifiers `// PT_NO_LOC`, dev-only fixtures
  `// PT_DEV_ONLY` — at the **end of a line**, never inside a `<<` chain (it comments out the rest).
- **`playtape_workspace.cpp` is ~3,300 lines.** Don't add views or settings pages to it; new file + glue only.
- **Polling.** No new periodic timers while the window is hidden or no game runs. Prefer OBS signals
  (`hooked`/`unhooked`, frontend events).
- **Never drive the app with SendKeys/mouse events** on the owner's PC; use `--ui-tour`.
- **Tests run headless** with `set_test_mode(true)`; OBS frontend calls are skipped in test mode — keep new OBS calls
  behind the same guard. Services are singletons shared by all suites: a test that changes one must restore it.
  Use `PT_CHECK` (`tests/pt_check.hpp`), never `assert()` (removed in RelWithDebInfo).
- **`QT_QPA_PLATFORM=minimal`** for headless tests; if it leaks into the shell that starts `PlayTape.exe`, the app
  runs without a window and with boxes instead of letters.
- **`QString::arg()`** consumes `%01`, `%1`… even in `"frame_%%01d"`. Build ffmpeg patterns by concatenation.
- **`__DATE__`/`__TIME__` are "1"** (`/Brepro`). Commit hash/date come from generated `playtape_gitinfo.h`.
- **Recycle Bin:** `SHFileOperation`/`moveToTrash` "without confirmation" silently deletes files that don't fit the bin.
  Automatic deletes must check `ClipIndexManager::recycle_bin_accepts()`.
- **Shell heredocs** on this machine can mangle backslashes (`\\n`, `\\b`). Use a file-edit tool or a script file
  for C++ with escapes, then re-read the diff.

## Rules

1. **Don't touch upstream OBS code** (`libobs*`, `deps/`, other plugins) unless the task explicitly requires it.
2. **Honesty about verification.** Never claim a game test, FPS/frametime measurement or hardware result you did
   not run. Write `NOT TESTED`. Synthetic tests ≠ real-game tests.
3. **Tests:** new logic ships with tests; `test-playtape-core.exe` stays 100% PASS.
4. **Localization:** every user-facing string in both `en-US.ini` and `pl-PL.ini`.
5. **User data is sacred:** never delete recordings (`%USERPROFILE%\Videos\PlayTape`), configs or the user's OBS
   profile. Dev runs use `--portable`.
6. **Performance first:** no idle polling, no rendering when hidden, hardware encoders by default. Measure, don't assume.
7. **Licensing:** GPL-2.0-or-later. Keep `COPYING`, `AUTHORS`, copyright headers and OBS attribution. No OBS logos/branding.
8. **Versioning:** only in `plugins/playtape-core/playtape-version.cmake`. Bump with
   `.\scripts\bump-version.ps1 -Version x.y.z -Suffix tag` (also updates the installer and script defaults).
   Add the version to "Historia wersji" in `STATUS.md`.
9. **Git:** branch + PR to `main`, small focused commits. Never force-push `main`. Don't commit `build_x64/`,
   `dist/`, `scratch/`, `.deps/` (root `.gitignore` excludes everything not explicitly allowed).
10. **GitHub Actions:** the only allowed workflow is `.github/workflows/playtape-logic.yml`. Upstream OBS workflows
    were removed on purpose; don't restore them or add Windows workflows without an owner decision.
