# AGENTS.md — instructions for AI coding agents

The single source of instructions for every agent working on this repository (Claude Code, Codex, Copilot,
OpenCode, DeepSeek, Cursor, …). There is no `CLAUDE.md`; don't add one or other per-tool instruction files.

## Project

**PlayTape** is a lightweight Windows 11 game recorder: replay buffer first (starts with the game, one hotkey saves
a clip), clip library, simple trim/export. Local only — no accounts, cloud or telemetry — PL and EN, zero idle cost.
It is a **fork of OBS Studio** (`obsproject/obs-studio`, tag `33.0.1`, commit `65c320b`); almost everything in this
tree is upstream OBS, PlayTape's own code is small.

## Code map

| Path | What | Rule |
|---|---|---|
| `plugins/playtape-core/` | **All PlayTape logic and UI** (C++20, Qt 6): `core/` services, `frontend/` views, `platform/` Win32 | New features go here |
| `plugins/playtape-core/logic/` | Pure logic without OBS/Qt/Win32; also builds on Linux | Parsers, math, state machines |
| `plugins/playtape-core/tests/` | `test-playtape-core.exe` | Every change gets a test |
| `plugins/playtape-core/data/locale/{en-US,pl-PL}.ini` | UI strings | EN + PL for every new string |
| `frontend/` (a few files) | Minimal hooks into the OBS UI and branding | Only when a plugin hook is impossible; small diffs |
| `scripts/`, `installer/` | Build, checks, packaging, Inno Setup | |
| `docs/playtape/` | PlayTape docs (mostly Polish) | See "Documentation" |
| `libobs*/`, `deps/`, other `plugins/`, `README.rst` | Upstream OBS | **Do not modify** |

Details, threads, config files and the game → clip flow: `docs/playtape/ARCHITECTURE.md`.
Upstream sync: `docs/playtape/UPSTREAM_STRATEGY.md`. Licensing: `docs/playtape/LICENSING.md`.
Privacy: `docs/playtape/PRIVACY.md`.

## Owner's computer — hard limits

The owner may be gaming on this PC. Unless they explicitly allow it in the current session:

- never start PlayTape with a visible window, never run `-Tour` (use `-TourOffscreen`), no desktop screenshots;
- never stop a `PlayTape.exe` that was not started from `build_x64`; no simulated keyboard or mouse input
  (use `--ui-tour`); don't start games or touch their processes and files;
- build at low priority (`agent-check.ps1` does);
- don't install or uninstall software, don't download large archives, don't change system or global tool settings.

## Safety and data

- Never delete or modify the owner's recordings (`%USERPROFILE%\Videos\PlayTape`), configs or OBS profile.
  Development runs always use `--portable`.
- Don't remove features, protections or owner-approved experimental features (Smart Clips stays, DEC-9).
- Automatic file deletes must check `ClipIndexManager::recycle_bin_accepts()`.
- Never publish a release, tag, or change repository visibility or licensing without the owner's decision.
- **Honesty:** never claim a game, FPS, hardware or live-UI test you did not run — write **NOT TESTED**.

## Autonomy

Decide implementation questions yourself and keep going; adapt when a card no longer matches the code and say so in
the PR. Ask the owner only for product decisions (`DEC-*` in `BACKLOG.md`), for anything under the two sections above,
and for publishing. Skip 👤 (owner only) and ❓ (waits for a decision) tasks and mention them in the report.

## Start of a session

Read `docs/playtape/STATUS.md` and the current table in `docs/playtape/ROADMAP.md`; then only the card of your task in
`docs/playtape/BACKLOG.md`. Everything else on demand. During the refactoring stage also
`docs/playtape/CODEHEALTH_PROGRESS.md`.

## Coding rules

- Target **Code Health 10.0** for new and heavily reworked code; simple functions, RAII, tests with the change.
- Pure decisions go to `logic/` (or a pure file in `core/` when they need core types) with tests.
- **Performance first:** no idle polling, no timers or rendering while hidden, hardware encoders by default.
  Prefer OBS signals and frontend events. Measure, don't assume.
- **Licensing:** GPL-2.0-or-later. Keep `COPYING`, `AUTHORS`, copyright headers and OBS attribution; no OBS branding.
- **Version** lives only in `plugins/playtape-core/playtape-version.cmake` (bump with `scripts\bump-version.ps1`,
  then add it to "Historia wersji" in `STATUS.md`).

### Known pitfalls

- **Threads.** Game discovery listeners and OBS hotkey callbacks run off the main thread: no widgets, `QTimer`,
  `QTcpServer` or UI-touching frontend calls there; marshal with `core::post_to_main`.
- **Paths are UTF-8 strings.** Never build `std::filesystem::path` from `std::string`; use `to_path`/`to_utf8`
  (`core/path_utils.hpp`), `QString` or wide Win32 APIs. Test with `ąćęłńóśźż`.
- **OBS configs differ:** `obs_frontend_get_profile_config()` (basic.ini), `obs_frontend_get_user_config()`
  (user.ini), `App()->GetAppConfig()` (global.ini). Replay length lives in `RecRBTime` in basic.ini.
  Never silently overwrite the user's OBS settings.
- **UI strings:** `tr_text(...)` or `core_text(...)`/`core_text_arg(...)`. Mark persisted identifiers `// PT_NO_LOC`,
  dev-only fixtures `// PT_DEV_ONLY`, at the **end of a line** (inside a `<<` chain it comments out the rest).
- **`playtape_workspace.cpp` is glue:** new views and settings pages go in new files.
- **Tests are headless** (`set_test_mode(true)`): keep new OBS calls behind that guard, restore singletons you change,
  use `PT_CHECK`, never `assert()`. Don't leak `QT_QPA_PLATFORM=minimal` into a shell that starts the app.
- `QString::arg()` consumes `%01` in ffmpeg patterns — concatenate. `__DATE__` is fake (`/Brepro`); use
  `playtape_gitinfo.h`. Shell heredocs can mangle backslashes in C++ — use a file-edit tool.

## Build and test (Windows)

```powershell
git submodule update --init --recursive
cmake --preset windows-x64                                   # first time
cmake --build --preset windows-x64 --target playtape-core    # fast: only PlayTape
.\scripts\agent-check.ps1                                    # build + tests + ctest + locale -> RESULT: GREEN
.\scripts\agent-check.ps1 -TourOffscreen                     # plus UI screenshots without windows
```

Linux/macOS (cloud agents) can only build `logic/` and run the Python checks; for other code write
**Compiled: no**, list what must be built on Windows, mark the ROADMAP row 🔧. Full commands, tools, portable run and
the UI tour: `docs/playtape/DEVELOPMENT.md`.

## Code Health (CodeScene CodeHealth MCP) — mandatory

- **Code Health is authoritative** for maintainability; don't guess, call the CodeHealth MCP tool.
- Scope is **PlayTape-authored code**. Never refactor upstream OBS to improve a score; in upstream files with
  PlayTape hooks judge only PlayTape's lines.
- Required gates for every code change (C, C++, Python, PowerShell, …):
  1. **Before modifying** a source file: `code_health_review` or `code_health_score`; note score and findings.
  2. **After implementing:** the same on every changed or new file; compare.
  3. **Before every commit** (docs-only included): `pre_commit_code_health_safeguard`.
  4. **Before opening a PR:** `analyze_change_set` against `main`.
- A regression is not done: refactor in small steps until restored. Never trade correctness, tests or a small diff
  for a score. If a finding can't or shouldn't be fixed, say why in the PR; don't self-merge a real regression
  without the owner's acceptance. Don't game the metric (exclusions, rule changes, moving complexity around).
- Prioritise with `list_technical_debt_hotspots_for_project` / `..._goals_for_project` (only for a CodeScene project
  that really is PlayTape), otherwise `code_health_score`. Background: `explain_code_health`,
  `explain_code_health_productivity`.
- CodeScene settings and sign-in are shared by all projects on this PC: **don't call** `set_config`, `login`,
  `logout`, `switch_account` or `select_project` unless the owner asks.
- No MCP available: write **Code Health: NOT RUN** in the PR.

## Git and GitHub workflow (one task = one branch = one PR)

1. `git pull` on `main`, then `agent-check.ps1`; if not GREEN, fixing it is the first task.
2. Task: the one the owner named, otherwise the first ⬜ row of the current ROADMAP "Plan" table whose dependencies
   are done. The card's acceptance criteria are the definition of done; split an `L` task.
3. Branch `agent/<id>-<slug>` unless your harness assigns one. Small focused commits
   (`feat(playtape): …`, `fix(playtape): …`, `refactor(playtape): …`, `docs(playtape): …`).
4. Implement and test; `agent-check.ps1` GREEN; Code Health gates; update docs in the same PR.
5. Push and open the PR: every `gh` command with `--repo 9Erza/PlayTape` (there is also an upstream remote),
   assignee `9Erza`, title like `fix(playtape): R-01 apply replay buffer length`.
6. Check CI. Then **merge it yourself** (`gh pr merge <n> --repo 9Erza/PlayTape --merge`) and pull `main`.
7. An unrelated bug: new card in `BACKLOG.md` and row in `ROADMAP.md`; not in this PR.

Branch hygiene: a work branch is temporary. After its PR merges, GitHub deletes the remote branch; delete the local
one with `git branch -d` (it refuses unmerged work) and run `git fetch --prune` regularly. Keep `main`, protected or
in-use branches (worktrees, releases) and every branch of an open PR. Don't keep branches only as history of finished
work, and never merge an old branch just to be able to delete it; ask the owner about unmerged ones.

Never force-push `main` or reset away others' work; don't commit `build_x64/`, `dist/`, `scratch/`, `.deps/`.
The only GitHub workflow is `.github/workflows/playtape-logic.yml` (path-filtered; a PR may have no checks, which
is not a pass). Don't restore upstream workflows or add Windows ones without an owner decision.

### Acceptance — when a PR may be merged

- `agent-check.ps1` `RESULT: GREEN`, CI (if any) green, Code Health gates passed.
- UI changes: looked at `scratch\ui-tour\*.png`; if the change can't be seen without windows, mark
  **UI NOT VERIFIED** and leave it unmerged.
- Behaviour changes in live paths that tests skip (capture, replay, audio, other real OBS/hardware use) that can't be
  verified here: leave the PR **unmerged**, say "needs in-game/hardware test", add the checklist section.

**PR body:** task ID and card link; what changed; **Compiled: yes/no**; tests; Code Health (before → after or
**NOT RUN**); manual test steps for the owner; risks.

**Talking to the owner:** in **Polish**, short: milestones, blockers, questions. Code, commits, PRs and this file in
English; PlayTape docs stay in Polish, public and release texts in the languages they already have.

## Documentation

One fact has one home; link to it instead of repeating it.

| Document (`docs/playtape/` unless noted) | Holds |
|---|---|
| `README.md` (root) | Public presentation |
| `STATUS.md` | Current state, what is verified, open blockers, this month's log, versions (~250 lines max) |
| `ROADMAP.md` | Product goal and the open plan with task states |
| `BACKLOG.md` | Cards of **open** tasks and owner decisions |
| `ARCHITECTURE.md` | Code map and technical decisions |
| `DEVELOPMENT.md` | Setup, build, test, run |
| `MANUAL_TEST_CHECKLIST.md` | What only the owner can test |
| `release/` | Release plan and gates (`RELEASE.md`), acceptance list, notes, dependency sources, notices |
| `LICENSING.md`, `UPSTREAM_STRATEGY.md`, `PRIVACY.md` | As named |
| `CODEHEALTH_PROGRESS.md` | Refactoring register, only while that stage runs |

- Before creating a document, find where the information already belongs; prefer updating. No per-session reports,
  new plans beside ROADMAP/BACKLOG, pasted chats, logs or terminal output.
- Same PR as the change: ROADMAP row, STATUS log entry (newest first, one paragraph, ≤5 lines:
  `**YYYY-MM-DD · ID.** [PR #n](…): what changed. What was checked. **NOT TESTED**: …`), checklist row for anything
  that needs a game.
- States: ⬜ todo · ✅ done · 🧪 done, waits for owner test · 🔧 in PR, not compiled · 👤 owner only · ❓ decision.
- Finished cards, closed plans, reports and temporary notes are **deleted** (Git and PRs keep history); keep only
  decisions and facts needed to continue. First task of a new month: drop last month's log entries.
- Keep this file short (about 200 lines): no dates, progress or results here.
