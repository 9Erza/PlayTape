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

## 7. Poprawki po opinii właściciela (2026-11-29)

Zakres dopisany do tego samego PR, bez uruchamiania aplikacji:

- **Mignięcie OBS przy starcie.** `OBSBasic::OBSInit()` nie pokazuje już okna OBS, gdy
  ustawiono `playtapeDeferWindowShow`; okno jest pokazywane po
  `PlayTapeWorkspace::initialize()`. Pozostał 5-sekundowy fallback, jeśli wtyczka nie
  zainicjuje UI (nie pokazuje okna przy starcie do zasobnika).
- **Podgląd w Studio.** Podgląd jest wyłączany przy wejściu do Studio, wyjściu z niego
  i przy starcie aplikacji; nie jest zapisywany w configu i nie może działać poza Studio.
- **Nawigacja.** Fokus klawiatury na nieaktywnym przycisku nawigacji ma tylko subtelną
  ramkę, a nie wygląd zaznaczonej zakładki.
- **Profil vs scena.** Etykieta to "Profil:" / "Profile:" z tooltipem wyjaśniającym,
  że profil gry trzyma ustawienia nagrywania i dźwięku, a scena kompozycji układ źródeł.
- **Właściwości i Filtry.** `source_dialog.qss` pokrywa teraz viewport `QAbstractScrollArea`
  (wcześniej malował się kolorem OBS `#1D1F26`), pola, listy, przewijanie, checkboxy i
  przyciski. Styl jest nakładany także wtedy, gdy workspace jest ukryty (Classic).
- **Odtwarzacz.** Klatki są dekodowane według zegara prezentacji, a nie po jednej na tick:
  klipy 120/240 fps nie zwalniają. `sws_scale` tworzy obraz od razu w rozmiarze podglądu,
  bez bufora 4K i bez `QImage::copy()` na każdą klatkę. Seek w trakcie odtwarzania
  przestawia zegar, a dekoder nie gubi się przy 30 fps.
- **Biblioteka i edytor.** Otwarcie odtwarzacza wstrzymuje `ClipPreviewCache` (miniatury
  nie konkurują o CPU), a ffmpeg generujący pasek klatek dostał `-threads 1`. Edytor nie
  uruchamia już blokującego `ffprobe` (do 2 s) przy każdym otwarciu klipu: badge szerokości,
  FPS, kodeka i liczby ścieżek audio korzysta z metadanych `NativeVideoPlayer`.

Weryfikacja po tych zmianach (bez uruchamiania PlayTape):

| Krok | Wynik |
|---|---|
| Kompilacja `playtape-core-static`, `test-playtape-core`, `obs-studio` (ClCompile) | PASS |
| `check-locale.py --strict` | PASS |
| `--studio-layout-only` 100%, 125%, 150% | **0 failures** |
| Test tła dialogu Właściwości (`QScrollArea` viewport) | `#101016`, PASS |
| Test odtwarzacza 240 fps: pozycja po 900 ms | 892 ms, PASS (dopuszczalne 650-1300) |
| Test odtwarzacza: seek na 1500 ms | 1500 ms, PASS |
| Test odtwarzacza: koniec klipu po 1800 ms | pozycja 2000 ms, timer zatrzymany, PASS |
| `--ui-tour`, zrzuty, fizyczne DPI, gra, FPS, anti-cheat | **NOT TESTED** |

Nadal obowiązuje warunek z sekcji 5: tour i merge dopiero po zamknięciu CS2 i potwierdzeniu
właściciela. Wydajność na prawdziwym klipie 4K AV1 nie była mierzona na maszynie właściciela.

## 8. Odbiór po zamknięciu CS2 (2026-11-29)

Właściciel potwierdził zamknięcie CS2. Uruchomiono pełny check:

```powershell
.\scripts\agent-check.ps1 -Tour
```

| Krok | Wynik |
|---|---|
| Build pełny | **OK** |
| `test-playtape-core` | **OK, 0 failures** |
| `playtape-logic` + ctest | **OK** |
| `check-locale.py --strict` | **OK** |
| UI literals | 34 (raport pomocniczy) |
| `--ui-tour` | **OK, 52 PNG, maximize/restore PASS** |
| `RESULT` | **GREEN** |

Obejrzane zrzuty:

- Studio 1280×720 i 1920×1080: puste Studio mieści się w oknie, podgląd jest wyłączony,
  a powrót do Studio (zrzut 16) nadal ma podgląd wyłączony. Nawigacja pokazuje właściwą
  zakładkę bez fałszywego zaznaczenia.
- `dialog_source_properties.png` i `dialog_source_filters.png`: jednolite ciemne tło
  `#101016`, pola, listy, przewijanie i przyciski w stylu PlayTape.
- Edytor: badge `2560x1440 • 60 FPS • LIBAOM-AV1`, pasek klatek widoczny; brak blokującego
  `ffprobe` przy otwieraniu.

To spełnia warunek wizualny z sekcji 5. Pozostają wyłącznie testy właściciela na sprzęcie:
fizyczne DPI/Snap/drugi monitor, prawdziwa gra, FPS/frametime, anti-cheat oraz realna
wydajność odtwarzania klipu 4K AV1 (syntetyczny test 240 fps nie jest pomiarem sprzętowym).
