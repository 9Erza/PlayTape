# STUDIO-04 — raport wdrożenia i odbioru wizualnego

Data: 2026-11-29
Gałąź: `agent/studio-04-empty-studio`
Commity: `cd10d0f06` (implementacja), `d1002f17d` (wpis w STATUS/ROADMAP), ten plik
PR: [#115](https://github.com/9Erza/PlayTape/pull/115) — **draft, nie scalony**

## 1. Cel i wynik

Puste Studio przy 1280×720 gubiło etykiety szybkich akcji dodawania źródeł, a przycisk
włączenia podglądu miał stałą szerokość 200 px i ucinał angielski tekst. Celem było
zachowanie wszystkich akcji, klawiatury i PL/EN przy 1280×720 oraz 125% Qt.

Wynik implementacji:

- Minimalna szerokość `StudioView` spadła z 1355 px do wartości mieszczącej się
  w obszarze treści 1040 px przy oknie 1280×720 (240 px nawigacji + marginesy).
- Mikser, pasek scen i karta pustego stanu zostały skrócone (ikony z tooltipami,
  procenty zamiast dB w etykiecie, krótsze opisy), więc nic nie wypycha panelu poza okno.
- Szybkie akcje mają krótkie etykiety (`+ Gra`, `+ Okno`, `+ Ekran`, `+ Kamera`,
  `+ Obraz`, `+ Tekst`, `+ Nakładka`) i pełne opisy w tooltipie oraz nazwie dostępności.
- Siatka akcji ma równe kolumny, odstępy 8/6 px i kompaktowe pole wewnętrzne.
- Przycisk podglądu nie ma już `setFixedWidth(200)`; rośnie do 420 px i mieści
  „Enable preview” / „Włącz podgląd”.
- Gdy nie ma zaznaczonego źródła, blok akcji wybranego źródła jest ukryty; karta pokazuje
  tylko stan „Brak zaznaczonego źródła”. Po zaznaczeniu źródła akcje wracają.
- Puste Studio ma mniejsze marginesy i zawijane opisy, więc mieści się przy 720 px.

## 2. Weryfikacja wykonana

W tej sesji **nie uruchamiano** PlayTape, OBS, `--ui-tour`, PresentMon ani żadnego testu
uruchamiającego wykrywanie gier, przechwytywanie lub enumerację okien. Nie dotykano CS2,
Steam, GSI ani anti-cheata. Testy pełnego `test-playtape-core` nie były uruchamiane, bo
ich `main` uruchamia m.in. `run_game_discovery_tests()` i `run_replay_controller_tests()`.

Uruchomiono wyłącznie:

```powershell
cmake --build --preset windows-x64 --target playtape-core test-playtape-core --parallel 8
python scripts/check-locale.py --strict
ctest --test-dir build-logic -C Debug --output-on-failure
.\build_x64\plugins\playtape-core\RelWithDebInfo\test-playtape-core.exe --studio-layout-only
$env:QT_SCALE_FACTOR='1.25'; .\build_x64\...\test-playtape-core.exe --studio-layout-only
$env:QT_SCALE_FACTOR='1.5';  .\build_x64\...\test-playtape-core.exe --studio-layout-only
```

Wyniki:

| Krok | Wynik |
|---|---|
| Build `playtape-core` + `test-playtape-core` | PASS |
| `check-locale.py --strict` | PASS (`Hardcoded Polish UI text: 0`) |
| `playtape-logic` ctest | PASS |
| `--studio-layout-only`, 100% | **0 failures** |
| `--studio-layout-only`, `QT_SCALE_FACTOR=1.25` | **0 failures** |
| `--studio-layout-only`, `QT_SCALE_FACTOR=1.5` | **0 failures** |
| CI `logic` na PR #115 | PASS |

Tryb `--studio-layout-only` tworzy wyłącznie `StudioView`, ustawia styl, rozmiar **1040×650**
(obszar treści okna 1280×720), pustą scenę i wyłączony podgląd. Nie inicjalizuje
`ServiceManager`, discovery, capture, urządzeń audio ani okien gier. Test sprawdza, że każdy
przycisk jest widoczny, ma niepusty tekst, politykę fokusu inną niż `NoFocus`, mieści
`sizeHint` i leży w obszarze Studio. Sprawdza też angielski tekst „Enable preview”, etykiety
głośności miksera i emisję `preview_requested(true)`.

## 3. Czego nie zweryfikowano — NOT TESTED

- Uruchomienie aplikacji, OBS, `--ui-tour` i zrzuty ekranu.
- Rzeczywisty wygląd pustego Studio przy 1280×720 i 125% na Windows.
- Fizyczne DPI, Snap, drugi monitor, zasobnik.
- Działanie akcji dodawania źródeł, kamery, nakładki URL i podglądu w działającej scenie.
- Nagrywanie, gra, FPS/frametime, anti-cheat.
- Pełny `test-playtape-core` (świadomie pominięty z powodu zakazu wykrywania gier).

## 4. Ryzyka

- Test layoutu używa `QT_QPA_PLATFORM=minimal` i syntetycznych etykiet; nie zastępuje
  zrzutu z prawdziwego Windows i skalowania systemowego.
- Krótkie etykiety (`+ Ekran`) są celowe; pełne nazwy są w tooltipach. Przy tłumaczeniu
  na kolejny język trzeba sprawdzić długość.
- Ukrycie akcji wybranego źródła przy braku zaznaczenia zmienia zachowanie karty z
  STUDIO-03 (wcześniej widoczna, ale wyłączona). Testy STUDIO-03 nadal przechodzą,
  ale właściciel powinien ocenić wizualnie.
- `--studio-layout-only` jest przeznaczony do bezpiecznych testów układu; nie należy
  traktować go jako zamiennika pełnego testu przed merge.

## 5. Dokładne kroki odbioru wizualnego dla Codexa

Warunek wstępny: CS2 zamknięte; właściciel potwierdził, że można uruchomić aplikację.
Nie uruchamiać tego w tej sesji.

1. Zbuduj gałąź `agent/studio-04-empty-studio`:
   ```powershell
   cmake --build --preset windows-x64 --target playtape-core test-playtape-core --parallel 8
   ```
2. Uruchom czysty profil portable (bez ruszania profilu OBS właściciela):
   ```powershell
   cd build_x64\rundir\RelWithDebInfo\bin\64bit
   .\PlayTape.exe --portable --multi
   ```
3. W Ustawieniach wybierz **English**, wróć do Studio. Scena musi być pusta, podgląd
   wyłączony.
4. Ustaw okno **1280×720** (lub użyj `--ui-tour` po potwierdzeniu, że CS2 jest zamknięte).
5. Sprawdź, że wszystkie siedem akcji ma widoczny tekst: **+ Game**, **+ Window**,
   **+ Screen**, **+ Camera**, **+ Image**, **+ Text**, **+ Overlay**. Najedź na każdą:
   tooltip ma pełny opis.
6. Sprawdź przycisk **Enable preview** — pełny tekst, bez ucięcia, widoczny fokus.
7. Naciśnij Tab od przycisku scen: fokus przechodzi przez akcje, Spacja/Enter uruchamia
   akcję (bez uruchamiania przechwytywania, jeśli scena jest pusta).
8. Powtórz dla **PL**: **+ Gra**, **+ Okno**, **+ Ekran**, **+ Kamera**, **+ Obraz**,
   **+ Tekst**, **+ Nakładka**, **Włącz podgląd**.
9. Uruchom tour z `QT_SCALE_FACTOR=1.25` (po zamknięciu CS2) i sprawdź zrzuty pustego
   Studio oraz brak przycięć. To jest nadal **NOT TESTED** po stronie agenta.
10. Dopiero po tym uruchom `.\scripts\agent-check.ps1 -Tour` i mergeuj PR, jeśli GREEN.

## 6. Stan gałęzi

- `agent/playtape-release-test-plan` pozostaje nietknięta (`1179f20db`), jej plan wydania
  jest źródłem kolejności prac.
- PR #115 jest draftem; nie scalono go i nie opublikowano wydania.
