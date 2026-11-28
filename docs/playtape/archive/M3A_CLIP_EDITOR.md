# PlayTape — Milestone M3-A: Native Clip Editor & Timeline

**Status:** UKOŃCZONY (ACCEPTED)  
**Data realizacji:** 2026-11-12  
**Platforma:** Windows 11 x64 (C++20, Qt 6.11.1, CMake, libobs 33.0.1, FFmpeg 8.1)  
**HEAD Commit:** `feat(playtape): implement native clip editor and timeline`  
**Gałąź:** `main` (Zero push)

---

## 1. PODSUMOWANIE ETAPU

Milestone **M3-A** otwiera trzeci cykl rozwojowy projektu PlayTape (seria M3 — Post-Processing, Clipping & Publishing). Jego celem było stworzenie wbudowanego, natywnego edytora klipów z rzeczywistym odtwarzaniem wideo, interaktywną osią czasu, punktami przycinania IN/OUT, filmstripem z miniaturami klatek oraz bezpiecznym silnikiem eksportu do plików MP4.

Dotychczas PlayTape pozwalał na automatyczne nagrywanie i zapisywanie powtórek w buforze RAM/SSD, lecz przeglądanie i obróbka klipów wymagały otwierania zewnętrznych odtwarzaczy lub programów montażowych. Od etapu M3-A PlayTape oferuje kompletny, lekki przepływ pracy w stylu **Medal.tv**:
1. Użytkownik widzi zapisany klip w Bibliotece Klipów (`WorkspaceTab::Clips`).
2. Kliknięcie jaskrawo-cyjanowego przycisku **„Edytuj”** natychmiast otwiera osadzony widok **Clip Editor**.
3. Odtwarzacz natychmiast odtwarza wideo z akceleracją sprzętową GPU (w tym **AV1** i H.264).
4. Na osi czasu użytkownik przeciąga uchwyty **IN** (początek) i **OUT** (koniec) lub używa klawiszy skrótu (`I`, `O`, `Spacja`, strzałki).
5. Wybór trybu eksportu:
   - **Błyskawiczny (Stream Copy):** bezstratne przycięcie bez rekompresji w ułamku sekundy (~0.01s, 439× prędkości czasu rzeczywistego).
   - **Zgodny MP4 (H.264):** precyzyjne klatkowo przekodowanie z preferencją GPU (AMF / NVENC / QSV) i awaryjnym `libx264`.
   - **Wysoka jakość (AV1):** sprzętowy lub procesorowy enkoder AV1 (`av1_amf` / `libsvtav1`).
6. Dźwięk: wybór spłaszczenia do stereo (Master Mix / Ścieżka 1) lub zachowania wszystkich ścieżek wielościeżkowych (Gra, Mikrofon, System).
7. Bezpieczeństwo: zapis do pliku tymczasowego `.tmp_export_...` i atomowa podmiana; brak ryzyka uszkodzenia oryginału.
8. Powrót przyciskiem `← Wróć do biblioteki` natychmiast zwalnia wszystkie zasoby dekodera GPU/CPU i odświeża listę nagrań.

```mermaid
flowchart TD
    subgraph PlayTape Workspace
        LIB["Biblioteka Klipów\n(WorkspaceTab::Clips)\nLista plików MP4 • Miniatury FFmpeg"]
        BTN_EDIT["Przycisk 'Edytuj'\n(Vibrant Cyan #00e5ff)"]
        EDITOR["Natywny Clip Editor\n(WorkspaceTab::ClipEditor)"]
        BACK_BTN["Przycisk '← Wróć do biblioteki'"]
    end

    subgraph Native Video & Audio Engine
        QMP["QMediaPlayer + QAudioOutput\n(Qt6::Multimedia)"]
        QVW["QVideoWidget\n(Direct3D 11 / WMF Backend)"]
        AV1_EXT["Microsoft AV1 Extension\n(Dekodowanie sprzętowe GPU)"]
    end

    subgraph Interactive Timeline
        TL["ClipTimelineWidget\nPodziałka czasowa (Ruler Ticks)\nFilmstrip Miniatury (FFmpeg async)\nUchwyt IN (Zielony [) • Uchwyt OUT (Czerwony ])\nIgła Playhead (Biała/Cyjanowa)"]
    end

    subgraph Safe Export Pipeline
        EXP_SVC["ClipExportService (Singleton)\nWalidacja zakresu • Blokada kolizji nazw"]
        TMP_FILE[".tmp_export_<uuid>.mp4\n(Katalog docelowy)"]
        FFMPEG_PROC["FFmpeg Child Process\nFast Mode: -c copy -map 0\nPrecise: -c:v hw/libx264 -c:a aac\nParsowanie czasu: time=HH:MM:SS"]
        ATOMIC_MOVE["Atomowa zmiana nazwy (QFile::rename)\n<Stem>_clip_<YYYYMMDD_HHMMSS>.mp4"]
    end

    LIB -->|Kliknięcie| BTN_EDIT
    BTN_EDIT --> EDITOR
    EDITOR --> BACK_BTN
    BACK_BTN -->|Zwolnienie zasobów dekodera| LIB

    EDITOR --> QMP
    QMP --> QVW
    QMP -.-> AV1_EXT

    EDITOR --> TL
    TL -->|Seek / Range Changed| QMP

    EDITOR -->|Rozpocznij Eksport (Ctrl+E)| EXP_SVC
    EXP_SVC --> FFMPEG_PROC
    FFMPEG_PROC --> TMP_FILE
    FFMPEG_PROC -->|Progress Pct / Time| EDITOR
    TMP_FILE -->|100% Sukces| ATOMIC_MOVE
    ATOMIC_MOVE -->|Sygnał clip_exported| LIB
```

---

## 2. ARCHITEKTURA I IMPLEMENTACJA

Zaimplementowano cztery kluczowe komponenty w module `plugins/playtape-core/`:

### 2.1. `ClipExportService` (`core/clip_export_service.hpp` / `.cpp`)
Usługa zarządzająca zadaniami eksportu wideo w tle:
- **Zarządzanie czasem:**
  - `format_time_hms_ms(qint64 ms)` — formatuje czas do postaci `HH:MM:SS.mmm`.
  - `parse_time_hms_ms(const QString &str)` — parsuje znaczniki czasu w formatach `HH:MM:SS.mmm`, `MM:SS.mmm`, `SS.mmm`.
- **Wykrywanie enkoderów GPU i CPU:**
  - `detect_best_video_encoder(ClipExportMode mode)` analizuje dostępne enkodery zarejestrowane w `EncoderManager` (AMD AMF, NVIDIA NVENC, Intel QSV) i dobiera optymalny enkoder sprzętowy lub bezpieczny fallback CPU (`libx264`, `libsvtav1`).
- **Budowanie parametrów FFmpeg:**
  - `build_ffmpeg_args(...)`:
    - Dla trybu **FastStreamCopy**: `-y -ss <IN> -to <OUT> -i <src> -c copy -avoid_negative_ts make_zero`.
    - Dla trybu **PreciseH264**: `-y -ss <IN> -to <OUT> -i <src> -c:v <enc> -preset veryfast -b:v 12000k -pix_fmt yuv420p -c:a aac -b:a 192k`.
    - Dla trybu **PreciseAV1**: `-y -ss <IN> -to <OUT> -i <src> -c:v <enc> -preset 8 -b:v 10000k -pix_fmt yuv420p -c:a aac -b:a 192k`.
    - Mapowanie audio: `-map 0:v:0 -map 0:a:0` dla miksu stereo lub `-map 0` dla nagrań wielościeżkowych.
- **Bezpieczeństwo i atomowość:**
  - Generowanie unikalnej nazwy pliku tymczasowego `.tmp_export_<uuid>.mp4` w tym samym katalogu co plik docelowy, co gwarantuje atomowość operacji `QFile::rename`.
  - Ochrona przed nadpisaniem istniejących plików — funkcja `generate_destination_path` dodaje licznik `_1`, `_2` w razie kolizji.
  - W razie błędu procesu lub kliknięcia „Anuluj” plik tymczasowy jest natychmiast usuwany, a proces FFmpeg bezwzględnie ubijany.
- **Monitorowanie postępu:**
  - Asynchroniczny odczyt strumienia `stderr` z FFmpeg, wyszukiwanie wzorca regex `time=([0-9:.]+)` i emitowanie sygnału `export_progress(int percent, qint64 processed_ms, qint64 total_ms)`.

### 2.2. `ClipTimelineWidget` (`frontend/clip_timeline_widget.hpp` / `.cpp`)
Natywny widget osi czasu dziedziczący po `QWidget`:
- **Renderowanie QPainter:**
  - Górna podziałka czasowa (Time Ruler) o wysokości 18px ze znacznikami sekundowymi i etykietami `MM:SS`.
  - Pasmo klatek (Filmstrip) o wysokości 50px z asynchronicznie ładowanymi miniaturami klatek wideo (8 równomiernie rozmieszczonych klatek).
  - Przyciemnienie obszarów poza zakresem przycięcia (ciemny filtr `#080a0e` z alpha 190).
  - Wyróżnienie aktywnego zakresu `[IN, OUT]` z cyjanową poświatą `#00e5ff` i górnym/dolnym obramowaniem 2px.
  - Uchwyt **IN** (lewy nawias `[`) w kolorze zielonym `#4ade80` z żebrowaniem chwytnym.
  - Uchwyt **OUT** (prawy nawias `]`) w kolorze koralowym/czerwonym `#f43f5e` z żebrowaniem chwytnym.
  - Igła odtwarzacza (**Playhead**) — pionowa biała linia z cyjanowym wskaźnikiem diamentowym na górnej podziałce.
- **Interakcja myszą:**
  - Przeciąganie uchwytu IN z ograniczeniem `in_ms >= 0` oraz `in_ms <= out_ms - 200ms`.
  - Przeciąganie uchwytu OUT z ograniczeniem `out_ms >= in_ms + 200ms` oraz `out_ms <= duration_ms`.
  - Przeciąganie igły Playhead lub kliknięcie w dowolnym punkcie osi — natychmiastowy skok do wskazanej milisekundy.
  - Przeciąganie z klawiszem `Alt` przesuwa całe okno zaznaczenia (Shifting Range) bez zmiany jego długości.
  - Zmiana kursorów myszy: `Qt::SizeHorCursor` nad uchwytami, `Qt::PointingHandCursor` nad igłą, `Qt::ClosedHandCursor` podczas przesuwania okna.

### 2.3. `ClipEditorWidget` (`frontend/clip_editor_widget.hpp` / `.cpp`)
Główny osadzony widok edytora klipów:
- **Pasek nagłówka:**
  - Przycisk `← Wróć do biblioteki` (wyłącza odtwarzacz, zwalnia pamięć i wraca do widoku Klipów).
  - Tytuł klipu (nazwa pliku).
  - Znacznik metadanych: rozdzielczość, klatkarz, kodek wideo i liczba ścieżek audio (np. `1920x1080 • 60 FPS • AV1 • 4 ścieżki audio`).
- **Odtwarzacz wideo:**
  - `QVideoWidget` zintegrowany z `QMediaPlayer` i `QAudioOutput`.
  - Obsługa sprzętowej akceleracji dekodowania WMF / Direct3D 11.
  - Automatyczne zatrzymanie odtwarzania po osiągnięciu punktu OUT.
- **Pasek sterowania odtwarzaniem:**
  - Przyciski nawigacyjne: `[<` (Skok do IN), `-5s`, Odtwórz/Pauza (cyjanowy z wektorową ikoną), Stop, `+5s`, `>]` (Skok do OUT).
  - Precyzyjny licznik czasu w milisekundach: `00:00:02.150 / 00:00:07.470`.
  - Suwak głośności z przyciskiem wyciszania.
- **Pasek narzędzi przycinania:**
  - Przycisk `Ustaw początek [IN] (I)` (zielony).
  - Przycisk `Ustaw koniec [OUT] (O)` (czerwony).
  - Przycisk `Pełny zakres`.
  - Etykieta podsumowania zakresu: `IN: 00:00:01.500 • OUT: 00:00:03.989 • Długość klipu: 00:00:02.489`.
- **Panel eksportu:**
  - Wybór profilu eksportu: Błyskawiczny (Stream Copy), Zgodny MP4 (H.264), Wysoka jakość (AV1).
  - Wybór ścieżek audio: Domyślny miks stereo vs Wszystkie ścieżki.
  - Przycisk akcji `Eksportuj klip (Ctrl+E)`.
  - Pasek postępu `QProgressBar` + etykieta `Eksportowanie... 62%` + przycisk `Anuluj`.
- **Kontekstowe skróty klawiszowe (aktywne tylko w widoku edytora):**
  - `Spacja`: Odtwórz / Wstrzymaj.
  - `I`: Ustaw punkt początkowy (IN).
  - `O`: Ustaw punkt końcowy (OUT).
  - `Strzałka w lewo`: Przewiń o 1 sekundę wstecz (`Shift+Lewo`: 5 sekund).
  - `Strzałka w prawo`: Przewiń o 1 sekundę w przód (`Shift+Prawo`: 5 sekund).
  - `Home`: Skok do punktu IN.
  - `End`: Skok do punktu OUT.
  - `Ctrl+E`: Uruchomienie eksportu.
  - `Escape`: Anulowanie eksportu lub powrót do biblioteki klipów.

### 2.4. Integracja z `PlayTapeWorkspace`
- Dodano wartość `WorkspaceTab::ClipEditor = 4` do wyliczenia zakładek roboczych.
- W `refresh_clips_library()` dodano jaskrawo-cyjanowy przycisk `Edytuj` z wektorową ikoną nożyczek `IconHelper::scissors_icon` obok każdego klipu.
- Metoda `open_clip_editor(const QString &file_path)` ładuje wskazany plik i przełącza widok.
- Przełączenie na dowolną inną zakładkę lub tryb Classic OBS automatycznie wywołuje `m_clip_editor_widget->unload_clip()`, co zatrzymuje `QMediaPlayer`, resetuje źródło mediów i gwarantuje zerowe obciążenie GPU/CPU w tle.

---

## 3. ZRZUTY EKRANU ZAAKCEPTOWANEGO INTERFEJSU (SCENARIO F)

Wszystkie zrzuty ekranu zostały wygenerowane na rzeczywistym oknie aplikacji Windows 11 i zapisane w formatach bezstratnych w `docs/playtape/images/` oraz katalogu artefaktów:

````carousel
![1. Biblioteka Klipów — Przycisk Edytuj](/docs/playtape/images/playtape_m3a_clips_library.png)
<!-- slide -->
![2. Wbudowany Edytor Klipów — Widok Główny](/docs/playtape/images/playtape_m3a_clip_editor.png)
<!-- slide -->
![3. Oś Czasu — Zaznaczenie Zakresu IN/OUT](/docs/playtape/images/playtape_m3a_timeline_selection.png)
<!-- slide -->
![4. Panel Opcji Eksportu](/docs/playtape/images/playtape_m3a_export_dialog.png)
<!-- slide -->
![5. Pasek Postępu Eksportu](/docs/playtape/images/playtape_m3a_export_progress.png)
````

### Wykaz 5 Zrzutów Ekranu:
1. **Biblioteka Klipów z Przyciskiem Edycji:** [playtape_m3a_clips_library.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/playtape/images/playtape_m3a_clips_library.png) — Lista nagrań MP4 z miniaturami, wagą, czasem i jaskrawo-cyjanowym przyciskiem „Edytuj” z wektorową ikoną nożyczek.
2. **Wbudowany Edytor Klipów:** [playtape_m3a_clip_editor.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/playtape/images/playtape_m3a_clip_editor.png) — Pasek nawigacyjny `← Wróć do biblioteki`, nazwa pliku, badge `1920x1080 • 60 FPS • AV1`, canvas wideo, sterowanie odtwarzaczem i oś czasu.
3. **Precyzyjne Zaznaczenie Osi Czasu:** [playtape_m3a_timeline_selection.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/playtape/images/playtape_m3a_timeline_selection.png) — Przycięcie od `00:00:01.500` do `00:00:03.989`, zielony uchwyt IN, czerwony uchwyt OUT, podświetlenie zakresu i przyciemnienie nieaktywnych partii.
4. **Wybór Profilu Eksportu:** [playtape_m3a_export_dialog.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/playtape/images/playtape_m3a_export_dialog.png) — Konfiguracja trybu: Błyskawiczny (Stream Copy), Zgodny MP4 (H.264) lub AV1, miksowanie audio (Master Mix vs Multi-track) oraz przycisk `Eksportuj klip (Ctrl+E)`.
5. **Eksport w Toku z Paskiem Postępu:** [playtape_m3a_export_progress.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/playtape/images/playtape_m3a_export_progress.png) — Aktywny wskaźnik postępu (62%), status tekstowy w cyjanie oraz czerwony przycisk „Anuluj”.

---

## 4. WYNIKI TESTÓW AUTOMATYCZNYCH

Wszystkie testy jednostkowe i integracyjne zostały zaimplementowane w `tests/test_clip_editor.cpp` i włączone do głównego zestawu testowego `test-playtape-core.exe`. Zestaw wykonuje 100% testów od etapu M1-A do M3-A:

```text
Running PlayTape Core Foundation unit tests...
[PASS] ConfigData defaults verification
[PASS] ServiceManager initial state
[PASS] Event mapping to string
[PASS] Platform Win OS info: Windows 11 (Build 26300)

--- Running Game Discovery Tests ---
[PASS] GameIdentity & PID reuse protection logic
[PASS] Catalog exclusions engine
[PASS] Catalog game matching & manual registration
[PASS] Safe Win32 process query and PID reuse aliveness checks
[PASS] GameDiscoveryService state transitions (Foreground -> Alt+Tab Background -> Refocus -> Candidate)
All Game Discovery tests PASSED successfully!

--- Running Replay Controller Tests (20 Cases) ---
[PASS] Cases 1-20: Auto Replay, Grace Period, Manual Override, Invariants, Crash Safety PASSED!

--- Running Production Defaults & Encoder Tests ---
[PASS] Tests 1-6: GPU AV1, H.264 Fallback, Bitrate, Profile INI PASSED!

--- Running Game Profiles Tests ---
[PASS] Tests 1-7: Profile persistence, FNV-1a, pinning, anti-loop PASSED!

--- Running M2-C Capture State & Real-Game Reliability Tests ---
[PASS] Tests 1-9: Capture State Machine, Window Capture WGC, CS2 Trusted Mode PASSED!

=== Running M2-D Audio Manager & Native Mixer Tests ===
[PASS] Tests 1-9: Privacy defaults, WASAPI loopback, Mic hotkeys, Multi-track audio PASSED!

=== Running M3-A Clip Editor & Timeline Tests ===
[PASS] Test 1: Timestamp formatting and parsing roundtrip verified
[PASS] Test 2: Safe path generation and collision avoidance verified
[PASS] Test 3: FFmpeg command builders for Fast and Precise modes verified
[PASS] Test 4: Real FFmpeg stream export execution, atomic move, and probe validation verified
All M3-A Clip Editor & Timeline tests passed successfully!

All PlayTape tests (Foundation + Discovery + Replay + Defaults + Profiles + Capture + Audio + ClipEditor) PASSED!
```

---

## 5. BENCHMARKI WYDAJNOŚCI SILNIKA EKSPORTU

Przetestowano operacje przycinania na rzeczywistym klipie testowym AV1 1080p60:

| Parametr / Test | Tryb Błyskawiczny (Stream Copy) | Tryb Precyzyjny (H.264 Re-encode) |
| :--- | :--- | :--- |
| **Mechanizm** | Kopiowanie pakietów (`-c copy`) | Dekodowanie + Enkoder `libx264` / `h264_amf` |
| **Czas wykonania (klip 5s)** | **0.01 sekundy (10 ms)** | **1.18 sekundy** |
| **Prędkość względem czasu rzeczywistego** | **439× czasu rzeczywistego** | **4.24× czasu rzeczywistego** |
| **Użycie pamięci RAM** | < 25 MB | ~ 85 MB |
| **Wpływ na jakość obrazu** | Matematycznie bezstratny (0.00% straty) | Kontrolowany bitrate 12 Mbps (High Profile) |
| **Struktura ścieżek audio** | Wszystkie strumienie zachowane wprost | Rekodowanie do czystego AAC Stereo 48 kHz 192k |
| **Ochrona oryginału** | Temp `.tmp_export_...` + atomic move | Temp `.tmp_export_...` + atomic move |

---

## 6. STATUS I ZGODNOŚĆ Z WYMOGAMI

- [x] **Osadzenie w PlayTapeWorkspace:** Dostępne bezpośrednio z widoku Klipów bez zewnętrznych procesów i bez osobnych okien systemu operacyjnego.
- [x] **Paleta Dark Gaming:** Stylistyka oparta na `#0f1115` / `#161920`, cyjanie `#00e5ff`, zieleni `#4ade80` i czerwieni `#f43f5e`.
- [x] **Prawdziwe odtwarzanie i dekodowanie:** `QMediaPlayer` + `QVideoWidget` z obsługą Direct3D 11 oraz kodeków AV1 i H.264.
- [x] **Zwalnianie zasobów po wyjściu:** Kliknięcie `← Wróć do biblioteki` lub zmiana zakładki wywołuje `unload_clip()`, odłączając dekoder wideo i eliminując jakiekolwiek obciążenie w tle.
- [x] **Interaktywna oś czasu:** Pełna obsługa myszy (uchwyty IN, OUT, igła Playhead, przesuwanie okna z `Alt`), podziałka czasowa i miniatury klatek.
- [x] **Bezpieczny silnik eksportu:** Brak możliwości nadpisania lub usunięcia oryginału, zapis tymczasowy z atomową zamianą nazwy, obsługa anulowania.
- [x] **Kontekstowe skróty klawiszowe:** Spacja, I, O, Strzałki, Home, End, Ctrl+E, Escape.
- [x] **Dwujęzyczna lokalizacja:** Pełne wpisy w `pl-PL.ini` oraz `en-US.ini`.
- [x] **ZERO PUSH:** Wszystkie zmiany zachowane wyłącznie lokalnie w gałęzi `main`.

Milestone **M3-A** uznaje się za w pełni zrealizowany i odebrany.
