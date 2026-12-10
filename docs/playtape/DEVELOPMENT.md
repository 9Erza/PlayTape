# PlayTape — Przewodnik Dewelopera (Development Guide)

## 1. Wymagania Środowiska (Windows 11 x64)

Aby poprawnie skonfigurować i zbudować projekt PlayTape, wymagane są następujące komponenty:

| Narzędzie | Wersja zweryfikowana w M0/M1 | Uwagi |
|---|---|---|
| **System operacyjny** | Windows 11 Pro 64-bit (build 26100+) | Zalecany włączony HAGS (Hardware Accelerated GPU Scheduling) |
| **Kompilator / IDE** | Visual Studio Build Tools 2026 / VS 2026 (MSVC 19.51+) | Wymagany zestaw narzędzi C++ i Windows SDK |
| **Windows SDK** | 10.0.26100.0 | Wymagane nagłówki DirectX i Windows Media |
| **CMake** | 3.28.0 lub nowszy (zweryfikowano z CMake 4.4.4) | Dostępny w zmiennej PATH |
| **Git** | 2.40+ (zweryfikowano z 2.55.0) | Z obsługą submodułów i dowiązań symbolicznych |
| **Python** | 3.10+ (zweryfikowano z Python 3.13) | Wymagany przez procesy generowania i skrypty pomocnicze |

---

## 2. Zarządzanie Zależnościami

Projekt PlayTape korzysta z oficjalnego mechanizmu automatycznego dostarczania zależności OBS Studio:
- Zależności są zdefiniowane w pliku `CMakePresets.json` w sekcji `dependencies`.
- Podczas pierwszego uruchomienia procedury konfiguracyjnej CMake automatycznie pobiera oficjalne, prekompilowane pakiety do katalogu `.deps/` i weryfikuje ich sumy kontrolne SHA-256:
  - **`obs-deps`** (FFmpeg 8.x, mbedTLS, x264, libcurl, freetype2, zlib, speexdsp, rnnoise, itp.)
  - **`obs-deps-qt6`** (Qt 6.11.1 z modułami Core, Gui, Widgets, Network, Svg)
  - **`cef`** (Chromium Embedded Framework dla wtyczki obs-browser)
- Dzięki temu nie ma potrzeby ręcznego instalowania Qt ani ręcznego kompilowania bibliotek zewnętrznych.

---

## 3. Procedura Konfiguracji i Kompilacji

### Krok 1: Klonowanie repozytorium (z submodułami)
```powershell
git clone --recursive https://github.com/9Erza/PlayTape.git C:\src\PlayTape
cd C:\src\PlayTape
git remote add upstream https://github.com/obsproject/obs-studio.git   # tylko do synchronizacji z OBS
git submodule update --init --recursive
```

### Krok 2: Konfiguracja CMake
Uruchom oficjalny preset konfiguracyjny dla Windows x64:
```powershell
cmake --preset windows-x64
```
Pliki wynikowe projektu (w tym rozwiązanie `.sln`) zostaną wygenerowane w katalogu `build_x64/`.

### Krok 3: Kompilacja pełnego projektu
```powershell
cmake --build --preset windows-x64 --parallel 14
```

### Krok 4: Szybka kompilacja tylko modułu PlayTape Core
Aby szybko przebudować tylko zmieniony moduł PlayTape bez pełnej rekompilacji OBS:
```powershell
cmake --build --preset windows-x64 --target playtape-core
```

### Krok 5: Uruchomienie testów jednostkowych i integracyjnych modułu
```powershell
cmake --build --preset windows-x64 --target test-playtape-core
$env:PATH = "$PWD\build_x64\rundir\RelWithDebInfo\bin\64bit;$env:PATH"
.\build_x64\plugins\playtape-core\RelWithDebInfo\test-playtape-core.exe
```
> **T-01:** testy używają makra `PT_CHECK` (`tests/pt_check.hpp`), które działa także w
> `RelWithDebInfo`; `test-playtape-core.exe` zwraca kod ≠ 0 przy porażce.

Testy weryfikują:
- Wartości domyślne konfiguracji i bezpieczną deserializację JSON.
- Stan cyklu życia i metryki `ServiceManager`.
- Mapowanie zdarzeń OBS Frontend API.
- Wykrywanie środowiska Windows 11.
- Silnik wykluczeń procesów (systemowych, przeglądarek, narzędzi i launcherów).
- Logikę tożsamości `GameIdentity` i ochronę przed recyklingiem identyfikatorów PID (`PID reuse protection`).
- Parsery bibliotek gier Steam (`libraryfolders.vdf`, `appmanifest_*.acf`) oraz Epic Games (`.item`).
- Pełną maszynę stanów detekcji gier (`NotRunning` -> `Foreground` -> `Background` -> `Refocus` -> `Candidate` -> `Exited`).
- Bezpieczną inspekcję procesów Win32 z uprawnieniami `PROCESS_QUERY_LIMITED_INFORMATION`.
- Pełną maszynę stanów Replay Controller (20 przypadków testowych M1-C):
  - Model własności (`PlayTapeAuto`, `PlayTapeManual`, `ExternalOrUser`).
  - Ochrona aktywnego bufora użytkownika/transmisji (nienaruszalność bufora zewnętrznego).
  - Wstrzymanie ręczne (`Manual Override`) zapobiegające restartowi w ramach tej samej sesji gry.
  - Zachowanie buforowania w tle (Alt+Tab) i powrót bez restartowania kodowania.
  - Okres karencji wyjścia z gry (`grace period`) i anulowanie po uruchomieniu kolejnej gry.
  - Kolejkowanie poleceń: odłożone zatrzymanie (`deferred_stop`) w trakcie zapisu klipu.
  - Eliminacja duplikatów żądań zapisu (`debouncing`).
  - Diagnostyka enkodera, ścieżek wyjściowych i obsługa zdarzeń profilu/wyjścia.
  - Inspekcja źródeł sceny (`ReadyGameCapture`, `ReadyWindowCapture`, `ReadyDisplayCapture`, `ReadySynthetic`, `Missing`, `NoScene`).
  - Natywny skrót klawiszowy OBS (`PlayTape.SaveReplay`).

---

## 4. Uruchamianie i Testowanie w Trybie Izolowanym (Portable Mode)

> [!IMPORTANT]
> Podczas testów deweloperskich **NIGDY** nie uruchamiaj aplikacji w trybie standardowym bez flagi portable.
> Może to nadpisać lub zmodyfikować profile produkcyjnego OBS Studio użytkownika w `%APPDATA%\obs-studio`.

### Lokalizacja binariów:
Skompilowane pliki wykonywalne oraz środowisko uruchomieniowe znajdują się w:
`build_x64/rundir/RelWithDebInfo/bin/64bit/PlayTape.exe`

### Bezpieczne uruchomienie:
1. Upewnij się, że w katalogu `build_x64/rundir/RelWithDebInfo/` istnieje plik znacznikowy `portable_mode.txt`.
2. Uruchamiaj aplikację z argumentami `--portable --multi`:
```powershell
cd build_x64\rundir\RelWithDebInfo\bin\64bit
.\PlayTape.exe --portable --multi
```
3. Cała konfiguracja, logi i sceny testowe będą zapisywane wyłącznie w podkatalogu:
`build_x64/rundir/RelWithDebInfo/config/PlayTape/` (starsze buildy deweloperskie mogą nadal używać `config/obs-studio/`, jeśli ten katalog już istnieje)

---

## 4a. Automatyczne zrzuty UI (`--ui-tour`, T-06)

Aplikacja sama przechodzi przez Gry, Klipy, wszystkie strony Ustawień i edytor (pierwszy istniejący klip) w
rozmiarach 1280×720 i 1920×1080, zapisuje PNG okna i zamyka się czysto (bez bannera awarii przy kolejnym starcie):

```powershell
cd build_x64\rundir\RelWithDebInfo\bin\64bit
.\PlayTape.exe --portable --multi --ui-tour C:\temp\ui-tour
```

Pliki: `<szer>x<wys>_<nr>_<widok>.png`. Nie używa myszy ani klawiatury, ale w tym trybie otwiera okna.
Gdy właściciel gra, tylko tryb bez okien.

**Bez okien na pulpicie (domyślnie, DEV-04):** `.\scripts\agent-check.ps1 -TourOffscreen` uruchamia tour z
`QT_QPA_PLATFORM=minimal:enable_fonts` (obs-deps nie ma wtyczki `offscreen`). Geometria okna natywnego i podgląd
OBS są wtedy `SKIPPED` (`window_geometry.txt`). W każdym trybie tour ma wyłączone wykrywanie gier.

**Przykładowe dane (UI-02):** tour tworzy `%TEMP%\PlayTape-ui-tour-<pid>` (plik-znacznik `.playtape-ui-tour`) z własnym
indeksem klipów, miniaturami i 10 klipami z ffmpeg (`testsrc2`, 2 gry + inne nagrania, jeden ulubiony, jeden Smart Clip).
Biblioteka skanuje wtedy tylko ten folder; prawdziwy folder nagrań i indeks portable nie są czytane ani zapisywane.
Folder znika przy zamknięciu usług; pozostałości po przerwanym tourze (starsze niż 1 h) usuwa następny tour.
Stan „bufor działa” i „gra wykryta” na stronie głównej jest wstrzykiwany (`apply_ui_state_snapshot`), bez gry i bez
uruchamiania wyjścia OBS. Na końcu powstaje `index.html`: galeria wszystkich PNG, oba rozmiary obok siebie. Uwaga: odtwarzacz wideo w edytorze bywa czarny na zrzucie (powierzchnia sprzętowa).

## 4b. Logika bez OBS/Qt i testy

Czysta logika jest w `plugins/playtape-core/logic/` i buduje się samodzielnie:

```powershell
cmake -S plugins/playtape-core/logic -B build-logic
cmake --build build-logic
ctest --test-dir build-logic -C Debug --output-on-failure
```

Plugin i `test-playtape-core` linkują jedną bibliotekę `playtape-core-static`;
nowe wspólne źródła dopisujesz tylko w `plugins/playtape-core/CMakeLists.txt`.
Testy główne: `build_x64\plugins\playtape-core\RelWithDebInfo\test-playtape-core.exe`
(uruchamiają się bezgłowo, `QT_QPA_PLATFORM=minimal`).

## 4c. Wydanie

`release.ps1` przygotowuje wyłącznie instalator Windows, jego SHA-256 i notatki.
Poniższą weryfikację instalacji uruchom na fizycznym Windows 11 x64 w odrębnym
katalogu testowym, po sprawdzeniu, czy nie istnieje wpis instalacji PlayTape.
[Plan pierwszego wydania](INITIAL_RELEASE_PLAN.md)

```powershell
.\scripts\bump-version.ps1 -Version 0.20.0 -Suffix alpha.1
cmake --preset windows-x64 -B build_alpha
# Full build: the installer also needs libobs-d3d11/libobs-winrt and every OBS module.
# A build limited to --target obs-studio is not a runnable package.
cmake --build build_alpha --config RelWithDebInfo --parallel 8
.\scripts\package-portable.ps1 -StageOnly -Version 0.20.0-alpha.1 -BuildDir build_alpha -OutDir dist/alpha
.\scripts\build-installer.ps1 -Version 0.20.0-alpha.1 -StagingDir dist/alpha/staging -OutDir dist/alpha
.\scripts\verify-package.ps1 -InstallerOnly -NoInstall -Version 0.20.0-alpha.1 -DistDir dist/alpha
.\scripts\test-release-guards.ps1
.\scripts\package-sources.ps1 -Version 0.20.0-alpha.1 -Commit HEAD
```

`-NoInstall` sprawdza staging, metadane, skróty i granice instalatora bez uruchamiania
instalatora. Pełny odbiór (`-InstallerOnly` bez `-NoInstall`) wykonaj na czystym Windows 11 x64
na fizycznym Windowsie. Używaj tymczasowego katalogu instalacji i oddzielnych
danych testowych, także na bieżącym koncie Windows.
`package-sources.ps1` tworzy archiwum odpowiadających źródeł i manifest; nie publikuje go.

Dźwięki powiadomień można wygenerować ponownie: `python scripts/generate-sounds.py`.

## 5. Standardy Kodu i Narzędzia

- **C / libobs**: C11, zachowanie stylu OBS Studio (8-spacyjne taby, formatowanie wg `.clang-format`).
- **C++20 / Qt 6**: Standard C++20 (`target_compile_features(... cxx_std_20)`), nowoczesne wzorce RAII, wskaźniki `QPointer` dla bezpieczeństwa cyklu życia obiektów Qt, brak wyjątków na granicy C ABI libobs.
- **Zasada izolacji zmian**: Wszystkie nowe pliki PlayTape umieszczane są w wydzielonych katalogach (`plugins/playtape-core/`, `plugins/playtape-*`).
- **Lokalizacja**: Wszystkie teksty interfejsu definiowane są w plikach `.ini` w katalogu `data/locale/` i pobierane funkcją `obs_module_text()`.
