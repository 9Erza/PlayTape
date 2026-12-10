# AGENTS.md — instructions for AI coding agents

This file is the single source of truth for any agent working on this repo
(Claude Code, Codex, DeepSeek, Cursor, Copilot, …). `CLAUDE.md` only points here.
Read it fully before changing anything.

## What this repository is

**PlayTape** is a lightweight Windows 11 game recorder (replay buffer first,
clip library, simple trim/export) built as a **fork of OBS Studio**
(`obsproject/obs-studio`, base tag `33.0.1`, commit `65c320b`).

- Product vision (PL): `docs/playtape/PRODUCT_VISION.md`
- Current state and what is verified: `docs/playtape/STATUS.md`  ← start here
- What to do next: `docs/playtape/ROADMAP.md` (ordered task list) and
  `docs/playtape/BACKLOG.md` (one card per task: files, steps, acceptance criteria)
- Why those tasks exist: `docs/playtape/AUDIT_2026-12-10.md` (current, findings `AU2-*`) and `docs/playtape/AUDIT_2026-11-27.md` (findings with IDs like `R-1`)
- What only the owner can test (games, FPS, anti-cheat): `docs/playtape/MANUAL_TEST_CHECKLIST.md`
- Architecture (PL, partly outdated — describes M1; see audit A-5): `docs/playtape/ARCHITECTURE.md`
- Build / test / run (PL): `docs/playtape/DEVELOPMENT.md`
- Upstream sync rules (PL): `docs/playtape/UPSTREAM_STRATEGY.md`
- Licensing (PL): `docs/playtape/LICENSING.md`
- Milestone history (archived, read only when you need old context): `docs/playtape/archive/M1A_*.md` … `M5F_*.md`

Almost everything in this tree is upstream OBS. PlayTape's own code is small and
lives in a few places — see the map below.

## Quick start for a new agent (updated 2026-12-10)

Check the current branch and open pull requests. The latest work and next milestones are in STATUS.md and ROADMAP.md.

> **The owner may be gaming on the same PC (2026-12).** Unless the owner explicitly allows it in this
> session: never start PlayTape with a visible window, never run `-Tour`, never take screenshots of the
> desktop, never stop a `PlayTape.exe` that was not started from `build_x64`, and build with low
> priority. If you cannot verify a UI change without windows, ship it as a PR marked
> **UI NOT VERIFIED** and leave it unmerged. Work on code, features and performance first.

1. `git pull`, then run **`.\scripts\agent-check.ps1`** (no `-Tour` while the owner plays). It builds
   everything, runs `test-playtape-core`, the logic ctest, `check-locale.py --strict` and prints
   `RESULT: GREEN`. Expect GREEN before you start; if not, fixing that is your first task. With the
   owner's permission, `-Tour` also takes screenshots of every view and dialog into `scratch\ui-tour\`
   and checks maximize/restore in window_geometry.txt (it opens windows on the desktop).
2. Read the **"Plan 2026-12"** table at the top of `docs/playtape/ROADMAP.md` (from
   `docs/playtape/AUDIT_2026-12-10.md`) and take the first unfinished, unblocked row. "Gdzie = Linux"
   rows can be done and verified by cloud agents; "Windows" rows need an MSVC build.
   **GIT-01 first:** the 0.20.0-alpha.1 work (#142–#151) is still in draft PRs, not on `main`.
3. Per task: branch `agent/<id>-<slug>` → change + test → `agent-check.ps1` GREEN → look at the
   relevant `scratch\ui-tour\*.png` if UI changed → PR (template below) → **merge it yourself**
   (`gh pr merge <n> --repo 9Erza/PlayTape --merge`). The owner allows self-merge when the
   check is GREEN; never merge RED, never force-push `main`.
4. In the same PR: ROADMAP row (`✅`, or `🧪` when only an in-game test by the owner is left),
   a dated `STATUS.md` entry, and a `MANUAL_TEST_CHECKLIST.md` row for anything that needs a game.
5. Every `gh` command needs `--repo 9Erza/PlayTape` (the checkout also has an upstream remote).
   PR body starts with the attribution lines your harness requires; assign `9Erza`.
6. Talk to the owner in **Polish**; code, commits and PRs in English. Report only milestones,
   blockers and questions. Never claim a game/FPS test you did not run — write **NOT TESTED**.
7. The local folder may be renamed from `PlayTape-OBS` to `PlayTape`. Nothing in the repo depends
   on the folder name; after a rename delete `build_x64\CMakeCache.txt` and `build_x64\CMakeFiles`
   and run `cmake --preset windows-x64` once.

Useful tools that already exist:

| Tool | Use |
|---|---|
| `scripts\agent-check.ps1 [-Jobs n] [-Tour -AllowWindows]` | Build + all checks at low priority (+ screenshots, opens windows). Logs in `scratch\agent-check\` |
| `PlayTape.exe --portable --multi --ui-tour <dir>` | Screenshots of every page at 1280×720 and 1920×1080, wizard, toast, dialogs (`dialog_*.png`), then a clean exit. The **only** allowed way to "see" the UI — never drive the app with SendKeys/mouse on the owner's PC |
| `python scripts/check-locale.py --strict` | EN/PL keys complete, no duplicate keys, no hardcoded Polish literals (CI runs it) |
| `python scripts/check-ui-literals.py` | Report of literals passed straight to UI calls without `tr_text` (36 known: brand names, units, formats) |
| `scripts\measure-idle.ps1` | Idle CPU/RAM of the running app (P-03) |
| `PT_TEST_GRAB_DIR=<dir>` | Widget tests that support it save a PNG there (e.g. zoomed timeline) |

## Where PlayTape code lives

| Path | What | Rule |
|---|---|---|
| `plugins/playtape-core/` | **All PlayTape logic and UI** (C++20, Qt 6): game discovery, replay controller, profiles, clip library/editor, audio, hotkeys, diagnostics, smart clips (CS2 GSI, LoL API), tray, updates | Put new features here |
| `plugins/playtape-core/tests/` | Unit/integration tests → `test-playtape-core.exe` | Every change gets a test |
| `plugins/playtape-core/data/locale/{en-US,pl-PL}.ini` | UI strings | EN + PL for every new string, no hardcoded UI text |
| `frontend/` (a few files) | Minimal hooks into OBS UI (OBSApp, OBSBasic*, obs-main, branding, `PlayTape.exe` output name) | Touch only when a plugin hook is impossible; keep diffs small |
| `scripts/*.ps1` | Build, portable/installer packaging, verification | |
| `installer/playtape_setup.iss` | Inno Setup installer | |
| `docs/playtape/` | PlayTape docs | Update STATUS.md when you finish work |
| `libobs*/`, `deps/`, other `plugins/` | Upstream OBS | **Do not modify** (see UPSTREAM_STRATEGY.md) |

To list every file PlayTape changed vs upstream:
`git diff --stat 65c320b HEAD -- . ':!plugins/playtape-core' ':!docs'`

## Build, test, run (Windows only)

Requirements: Windows 11 x64, VS 2026 / Build Tools (MSVC 19.51+), Windows SDK
10.0.26100, CMake ≥ 3.28, Python 3.10+, Git. Dependencies (obs-deps, Qt 6, CEF)
are downloaded automatically by CMake into `.deps/`.

```powershell
git submodule update --init --recursive
cmake --preset windows-x64                                    # first time only
cmake --build --preset windows-x64 --target playtape-core      # fast: only PlayTape
cmake --build --preset windows-x64 --parallel 8                # full build
# tests
cmake --build --preset windows-x64 --target test-playtape-core
$env:PATH = "$PWD\build_x64\rundir\RelWithDebInfo\bin\64bit;$env:PATH"
.\build_x64\plugins\playtape-core\RelWithDebInfo\test-playtape-core.exe
# run (ALWAYS portable, never touch the user's real OBS profile in %APPDATA%)
cd build_x64\rundir\RelWithDebInfo\bin\64bit; .\PlayTape.exe --portable --multi
# screenshots of every view and dialog without mouse/keyboard, then a clean exit (T-06, UX-14a)
.\PlayTape.exe --portable --multi --ui-tour C:\temp\ui-tour
# or everything at once (build, tests, logic, locale; tour only with -AllowWindows):
.\scripts\agent-check.ps1 -Tour -AllowWindows
# packaging
.\scripts\package-portable.ps1; .\scripts\build-installer.ps1; .\scripts\verify-package.ps1
```

Agents on Linux/macOS cloud machines **cannot build or run** the full project. They
*can* build and test the platform-independent logic library (T-02):

```bash
cmake -S plugins/playtape-core/logic -B build-logic
cmake --build build-logic
ctest --test-dir build-logic --output-on-failure     # MSVC: add -C Debug
```

The plugin and `test-playtape-core` link one static library (`playtape-core-static`),
so add new shared sources to `plugins/playtape-core/CMakeLists.txt` once only.
`playtape-logic` currently covers VDF/ACF/Epic parsing, semver, OBS window strings,
recording math, aspect-fit, game session state, highlight rules, capture-source
planning, audio channel constants, encoder selection, quality presets, export/share
planning, clip naming, short clips, library cleanup, bookmarks, timeline view, filmstrip,
grid layout, date groups, user games and session summaries.

Put pure logic (parsers, math, state machines without OBS/Qt/Win32) into
`plugins/playtape-core/logic/` so it can be tested there. For everything else: make the
change, keep it small, say clearly in the PR that it was not compiled, and list what
the owner must build/test on Windows. Re-read your diff
for compile errors (includes, signatures, Qt/OBS API names) — nobody else will
catch them before the owner builds.

What runs on Linux: the logic library (commands above) and the Python checks
(`python scripts/check-locale.py --strict` must exit 0). CI (`.github/workflows/playtape-logic.yml`)
runs exactly these on every push.

> **Tests:** use `PT_CHECK` (`tests/pt_check.hpp`), never `assert()` — MSVC removes
> `assert` in `RelWithDebInfo` (`/DNDEBUG`). Test results before T-01 proved nothing.

## How to work autonomously

1. Read STATUS.md and ROADMAP.md. Take the first unfinished, unblocked card in
   the **Przebudowa produktu** priority table. Once those cards are done, take
   the first unchecked task in the lowest remaining milestone. Skip 👤 and ❓.
   If the owner named a task, do that one first.
2. Open its card in `BACKLOG.md` and the referenced finding in the audit. The
   card lists files, steps and acceptance criteria — treat acceptance criteria
   as the definition of done. If the code no longer matches the card (someone
   already changed it), adapt and say so in the PR.
3. One task = one branch = one PR to `main`. Branch: `agent/<task-id>-<slug>`
   (e.g. `agent/r-01-buffer-length`) unless your harness assigns a branch name.
   PR title: `fix(playtape): R-01 apply replay buffer length`.
4. PR description must contain: task ID and link to the card; what changed;
   **Compiled: yes/no**; tests added/changed; **manual test steps for the owner**
   (copy the relevant row from `MANUAL_TEST_CHECKLIST.md`); risks.
5. In the same PR: tick the task in `ROADMAP.md` (`✅`, or `🧪` if it still needs
   an owner test) with the PR link, and add a short dated entry to `STATUS.md`.
6. Found a new bug? Add a new card to `BACKLOG.md` (next free ID in that area)
   and a row in `ROADMAP.md`. Don't fix unrelated things inside another task's PR.
7. Never make owner decisions (`DEC-*` in `BACKLOG.md`) yourself. If a task
   needs one, skip to the next task and mention it in your final report.
8. If a task is bigger than its size estimate, split it (e.g. `A-01a`, `A-01b`)
   and ship the first part.

## Known pitfalls in this codebase (read before coding)

- **Threads.** `GameDiscoveryService` calls its listeners from a WinEvent-hook
  thread and a reconciliation thread; OBS hotkey callbacks come from the OBS
  hotkey thread. Do **not** call Qt widgets, start `QTimer`/`QTcpServer`, or call
  OBS frontend functions that touch the UI from those threads. Marshal to the main
  thread with `core::post_to_main(...)` (`core/main_thread.hpp`, R-04).
- **Paths are UTF-8 strings, Windows APIs are not.** Never construct
  `std::filesystem::path` from a UTF-8 `std::string` directly (MSVC uses the ANSI
  code page). Use `std::filesystem::u8path` / the helper from task L-05, `QString`,
  or wide Win32 APIs (`CreateFileW`). Test with Polish characters (`ąćęłńóśźż`).
- **OBS config files.** `obs_frontend_get_profile_config()` (basic.ini: output,
  video), `obs_frontend_get_user_config()` (user.ini) and the app config
  (`App()->GetAppConfig()`, global.ini) are different files. Check which one OBS
  actually reads for a key before writing it (see audit U-1).
- **Don't silently overwrite the user's OBS settings** (resolution, FPS, encoder,
  rate control). Set defaults once; change values only on explicit user action.
- **Replay buffer length** lives in OBS (`SimpleOutput/RecRBTime`, `AdvOut/RecRBTime`),
  not only in PlayTape's `Config` (audit R-1).
- **UI strings:** use `tr_text("PlayTape.Area.Key", ...)` (frontend) or `core_text(...)`/`core_text_arg(...)`
  (`core/core_text.hpp`) and add the key to both `.ini` files. `check-locale.py --strict` fails on any
  hardcoded Polish literal (mark persisted identifiers with `// PT_NO_LOC`, dev-only fixtures with `// PT_DEV_ONLY`).
- **`playtape_workspace.cpp` is still ~3,700 lines.** Don't add new views or settings
  pages to it; create a new file (see task A-01) and keep the workspace as glue.
- **Polling.** No new periodic timers that run while the window is hidden or no
  game is running. Prefer OBS signals (`hooked`/`unhooked`, frontend events).
- **Never drive the app with SendKeys/mouse events** on the owner's PC: input can land in the owner's
  active window. Use `--ui-tour` (T-06) for screenshots.
- **Tests run headless with `set_test_mode(true)`** on the services; OBS frontend
  calls are skipped in test mode. Keep new OBS calls behind the same guard.
- **Services are singletons shared by every test suite** in one process. A test that changes
  one (`ClipIndexManager::initialize(dir)`, test mode, replay state) must restore it.
- **`QT_QPA_PLATFORM=minimal`** is set for headless tests; if it leaks into the shell that starts
  `PlayTape.exe`, the app runs without a window and with boxes instead of letters.
- **`QString::arg()` placeholders:** `%01`, `%1`… inside a literal are always consumed, even in
  `"frame_%%01d"` (ED-03). Build ffmpeg patterns by concatenation.
- **`__DATE__`/`__TIME__` are "1"** (OBS builds with `/Brepro`). Commit hash/date come from the
  generated `playtape_gitinfo.h` (`cmake/gitinfo.cmake`, rebuilt every build).
- **Recycle Bin:** `SHFileOperation`/`moveToTrash` with "no confirmation" silently deletes files
  that do not fit the bin. Automatic deletes must check `ClipIndexManager::recycle_bin_accepts()`.
- **Marker comments** (`// PT_NO_LOC`, `// PT_DEV_ONLY`) go at the end of a line, never in the
  middle of a `<<` chain — that comments out the rest of the expression (bug in #71, fixed in #72).
- **Editing files from a shell heredoc** on this machine can mangle backslashes (`\\n`, `\\b`).
  Use your file-edit tool or a script file for C++ with escapes, then re-read the diff.

## Rules

1. **Don't touch upstream OBS code** (`libobs*`, `deps/`, other plugins) unless
   the task explicitly requires it. Prefer OBS plugin / frontend-API hooks.
2. **Honesty about verification.** Never claim a game test, FPS/frametime
   measurement or hardware result you did not actually run. Write `NOT TESTED`
   instead (as M5-B does). Synthetic tests ≠ real-game tests.
3. **Tests:** new logic in `playtape-core` ships with tests in
   `plugins/playtape-core/tests/`; `test-playtape-core.exe` must stay 100% PASS.
4. **Localization:** every user-facing string in both `en-US.ini` and `pl-PL.ini`.
5. **User data is sacred:** never delete recordings (`%USERPROFILE%\Videos\PlayTape`),
   configs or the user's OBS profile. Dev runs use `--portable`.
6. **Performance first:** no idle polling loops, no render when hidden, hardware
   encoders by default. Measure, don't assume (method: M5-B report).
7. **Licensing:** this is GPL-2.0-or-later software. Keep `COPYING`, `AUTHORS`,
   copyright headers and OBS attribution intact. Don't use OBS logos/branding.
8. **Versioning:** the version lives only in `plugins/playtape-core/playtape-version.cmake`
   (plugin, tests and `obs.rc` are generated from it). Bump with
   `.\scripts\bump-version.ps1 -Version x.y.z -Suffix tag`, which also updates
   `installer/playtape_setup.iss` and the defaults in `scripts/*.ps1` (E-03).
   Add the version to the history table in `docs/playtape/STATUS.md`.
9. **Git:** work on a branch, small focused commits (`feat(playtape): …`,
   `fix(playtape): …`, `docs(playtape): …`), open a PR to `main`. Never
   force-push `main`. Don't commit `build_x64/`, `dist/`, `scratch/`, `.deps/`
   (root `.gitignore` excludes everything not explicitly allowed).
10. **GitHub Actions:** upstream OBS workflows were removed on purpose (they would
    burn private-repo minutes and can't build PlayTape as-is). Don't restore them.
    The only allowed workflow is `.github/workflows/playtape-logic.yml` (T-04):
    Linux build/test of `playtape-logic` + `check-locale.py`. Don't add Windows/OBS
    workflows without an owner decision (self-hosted runner).
11. **Docs:** when you finish a task, update `docs/playtape/STATUS.md` (and
    ROADMAP.md if scope changed). Bigger milestones get their own
    `docs/playtape/M<n><x>_<NAME>.md` report, like the existing ones.
12. **Language:** code, commits and AGENTS.md in English; the owner prefers to be
    addressed in **Polish**; product docs in `docs/playtape/` are mostly Polish.
