# PlayTape — Przewodnik dewelopera

Jak skonfigurować, zbudować, przetestować i uruchomić projekt. Zasady pracy: [`AGENTS.md`](../../AGENTS.md),
kod: [`ARCHITECTURE.md`](ARCHITECTURE.md), wydanie: [`release/RELEASE.md`](release/RELEASE.md).

## Wymagania (Windows 11 x64)

Visual Studio 2026 lub Build Tools (MSVC 19.51+, C++), Windows SDK 10.0.26100, CMake ≥ 3.28, Python 3.10+, Git.
Zależności (`obs-deps` z FFmpeg i x264, Qt 6, CEF) pobiera CMake do `.deps/` i sprawdza SHA-256 według
`CMakePresets.json` — nic nie trzeba instalować ręcznie.

## Klonowanie i build

```powershell
git clone --recursive https://github.com/9Erza/PlayTape.git
```

```powershell
cmake --preset windows-x64
```

```powershell
cmake --build --preset windows-x64 --parallel 8
```

Szybka przebudowa samego modułu:

```powershell
cmake --build --preset windows-x64 --target playtape-core
```

Po zmianie nazwy lokalnego folderu usuń `build_x64\CMakeCache.txt` i `build_x64\CMakeFiles`, potem ponownie
`cmake --preset windows-x64`. Gdy potrzebujesz zdalnego `upstream`: [`UPSTREAM_STRATEGY.md`](UPSTREAM_STRATEGY.md).

## Sprawdzenie przed PR

```powershell
.\scripts\agent-check.ps1
```

Buduje wszystko w niskim priorytecie, uruchamia `test-playtape-core`, ctest logiki i `check-locale.py --strict`,
kończy się `RESULT: GREEN`. Logi: `scratch\agent-check\`. `-TourOffscreen` dodaje zrzuty UI bez okien.

| Narzędzie | Do czego |
|---|---|
| `scripts\agent-check.ps1 [-Jobs n] [-TourOffscreen \| -Tour -AllowWindows]` | Build i wszystkie kontrole; tylko `-Tour` otwiera okna |
| `python scripts/check-locale.py --strict` | Klucze EN/PL, duplikaty, polskie literały w kodzie (też w CI) |
| `python scripts/check-ui-styles.py` | Zapadka na style inline, kolory hex, małe pismo (`--update` po obniżeniu) |
| `python scripts/check-ui-literals.py` | Raport literałów w wywołaniach UI bez `tr_text` |
| `scripts\measure-idle.ps1`, `scripts\measure-fps.ps1` | CPU/RAM w spoczynku; FPS/frametime (właściciel) |
| `python scripts/generate-sounds.py` | Ponowne wygenerowanie dźwięków powiadomień |

Testy osobno:

```powershell
cmake --build --preset windows-x64 --target test-playtape-core
```

```powershell
$env:PATH = "$PWD\build_x64\rundir\RelWithDebInfo\bin\64bit;$env:PATH"; .\build_x64\plugins\playtape-core\RelWithDebInfo\test-playtape-core.exe
```

Testy działają bezgłowo (`QT_QPA_PLATFORM=minimal`, `set_test_mode(true)`), asercje tylko `PT_CHECK`
(działa w `RelWithDebInfo`; kod wyjścia ≠ 0 przy porażce). `PT_TEST_GRAB_DIR=<katalog>` zapisuje PNG z testów widgetów.

## Czysta logika (także Linux/macOS)

```bash
cmake -S plugins/playtape-core/logic -B build-logic
cmake --build build-logic
ctest --test-dir build-logic --output-on-failure     # MSVC: dodaj -C Debug
python scripts/check-locale.py --strict
```

CI (`.github/workflows/playtape-logic.yml`) robi to samo z `-Werror` i ASan/UBSan.

## Uruchamianie (zawsze portable)

Nigdy bez `--portable`: inaczej można nadpisać profil OBS użytkownika w `%APPDATA%\obs-studio`.

```powershell
cd build_x64\rundir\RelWithDebInfo\bin\64bit; .\PlayTape.exe --portable --multi
```

Konfiguracja i logi trafiają do `build_x64/rundir/RelWithDebInfo/config/PlayTape/` (starsze buildy:
`config/obs-studio/`, jeśli istnieje). Gdy właściciel gra, nie otwieraj okien.

## Zrzuty UI (`--ui-tour`)

`PlayTape.exe --portable --multi --ui-tour <katalog>` przechodzi przez wszystkie widoki, strony ustawień, kreator
i dialogi w 1280×720 i 1920×1080, zapisuje PNG i `index.html`, zamyka się czysto. Nie używa myszy ani klawiatury,
ale otwiera okna — bez okien: `agent-check.ps1 -TourOffscreen` (Qt `minimal:enable_fonts`; geometria okna natywnego
i podgląd OBS są `SKIPPED` w `window_geometry.txt`). Tour ma wyłączone wykrywanie gier i pracuje na przykładowych
klipach w `%TEMP%\PlayTape-ui-tour-<pid>` (folder znika przy zamknięciu; prawdziwa biblioteka nie jest czytana).
Stany „bufor działa” i „gra wykryta” są wstrzykiwane. Odtwarzacz w edytorze bywa czarny na zrzucie.

## Styl kodu

C++20 / Qt 6: RAII, `QPointer` dla obiektów Qt o niepewnym czasie życia, bez wyjątków przez granicę C ABI libobs.
C w stylu OBS według `.clang-format`. Teksty UI: patrz „Known pitfalls” w `AGENTS.md`.
