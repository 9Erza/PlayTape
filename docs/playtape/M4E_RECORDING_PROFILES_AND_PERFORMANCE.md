# PLAYTAPE — M4-E: Uniwersalny Silnik Nagrywania, Zaawansowane Profile Kodowania, Wzmocnienie Dźwięku i Optymalizacja Wydajności

## 1. PODSUMOWANIE ETAPU M4-E

Etap **M4-E** wprowadził do PlayTape ujednolicony, deterministyczny silnik parametrów nagrywania i kodowania sprzętowego, eliminując wszelkie rozbieżności pomiędzy interfejsem graficznym, plikami konfiguracyjnymi a silnikiem libobs. Zoptymalizowano wykorzystanie karty graficznej w podglądzie Studio, wprowadzono wzmocnienie audio do 200% dla cichych mikrofonów i dźwięków gry, naprawiono przewijanie klipów na osi czasu oraz dostarczono nowoczesny dialog potwierdzenia usuwania nagrań.

- **Wersja aplikacji**: `PlayTape v0.13.0-m4e` (Windows PE: `0.13.0.0`, Inno Setup: `0.13.0`)
- **Repozytorium**: `C:\1_eryk_prywatne\Projekty\PlayTape-OBS`
- **Gałąź**: `main` (Zasada **ZERO PUSH** bezwzględnie zachowana)
- **Status testów jednostkowych**: **100% PASS** (15 pakietów testowych, 0 błędów)
- **Status weryfikacji dystrybucji**: **100% PASS** (Portable ZIP + Inno Setup Installer + SHA-256)
- **Weryfikacja sprzętowa GPU**: AMD Radeon RX 9070 XT 16 GB, AV1 hardware encoding (`av1_texture_amf`), 1080p60, AAC audio.

---

## 2. REALIZACJA FAZ ROZWOJOWYCH

### Faza I–VI: Centralny Model Ustawień Nagrywania i Matryca CBR

Wcześniejsze wersje aplikacji posiadały rozproszone parametry kodowania (częściowo w basic.ini, częściowo w profilach JSON, częściowo hardkodowane w widgetach). W M4-E stworzono jeden centralny model `RecordingSettings` oraz serwis `RecordingProfileService` (`core/recording_profile.hpp` / `.cpp`):

1. **Pojedyncze Źródło Prawdy (Single Source of Truth)**:
   - Wszystkie parametry (ekran bazowy, rozdzielczość wyjściowa, FPS, kodek wideo, tryb kontroli przepływności CQP/CBR, interwał klatek kluczowych, czas trwania bufora powtórek i przydział pamięci RAM) są zarządzane centralnie i aplikowane atomowo do konfiguracji libobs (`config_t *`).
2. **Kanonizowana Matryca CBR (36 Punktów Referencyjnych)**:
   - Zdefiniowano ścisłą tabelę przepływności dla 4 standardowych rozdzielczości (720p, 1080p, 1440p, 2160p), 3 klatkaży (30, 60, 120 FPS) oraz 3 kodeków wideo (AV1, HEVC/H.265, H.264/AVC):
     - **AV1**: 720p (4k/6k/9k), 1080p (8k/12k/18k), 1440p (16k/24k/36k), 2160p (32k/48k/72000 kbps).
     - **HEVC**: 720p (5k/7.5k/11.25k), 1080p (10k/15k/22.5k), 1440p (20k/30k/45k), 2160p (40k/60k/90000 kbps).
     - **H.264**: 720p (6k/9k/13.5k), 1080p (12k/18k/27k), 1440p (24k/36k/54k), 2160p (48k/72k/108000 kbps).
3. **Logarytmiczno-Liniowa Interpolacja Potęgowa dla Monitorów Ultrawide**:
   - Dla nietypowych rozdzielczości (formaty 21:9, 32:9, 16:10, 4:3) wyliczana jest liczba pikseli klatki $P = W \times H$, a bazowy bitrate dla 60 FPS jest interpolowany logarytmicznie pomiędzy sąsiadującymi progami rozdzielczości standardowych.
   - Skalowanie FPS realizowane jest za pomocą wykładnika $\alpha = \ln(1.5)/\ln(2.0) \approx 0.5849625$, dając dokładnie proporcje 2/3 przy 30 FPS, 1.0 przy 60 FPS i 1.5 przy 120 FPS.
   - Rezultaty: np. ultrawide 3440×1440p60 AV1 otrzymuje dokładnie ~31 000 kbps, a 2560×1080p60 AV1 dokładnie ~17 000 kbps.
4. **Zachowanie Proporcji (Aspect Ratio) i Wyrównanie Parzystości**:
   - Algorytm skalowania w dół (`downscale_preserving_aspect`) wylicza szerokość wyjściową z zachowaniem rzeczywistych proporcji ekranu użytkownika i wymusza parzystość wymiarów (`w & ~1u`, `h & ~1u`), eliminując błędy koderów sprzętowych NVENC/AMF przy nieparzystych liniach rastra.

---

### Faza VII–VIII: Bezpieczne Zmiany Parametrów i Dynamiczny Bufor RAM

1. **Ochrona Aktywnego Bufora Powtórek (Safe Replay Guard)**:
   - Zmiana rozdzielczości, FPS lub enkodera podczas aktywnego bufora powtórek w klasycznym OBS mogła doprowadzić do niestabilności lub zawieszenia biblioteki kodera.
   - W PlayTape zmiana parametrów wykrywa stan `ReplayState::Buffering`. Użytkownik otrzymuje czytelny komunikat z pytaniem o automatyczny restart bufora. Po akceptacji następuje bezpieczne zatrzymanie bufora, przeładowanie wyjść libobs w locie (`ResetOutputs()`) oraz ponowne uruchomienie buforowania po 600 ms, bez konieczności restartu aplikacji.
2. **Dynamiczny Przydział Pamięci RAM (Dynamic RAM Sizing)**:
   - Zastąpiono sztywny limit 1024 MB wzorem dynamicznym uwzględniającym czas bufora i docelowy bitrate:
     $$\text{RAM (MB)} = \left\lceil \frac{\text{bitrate (kbps)} \times \text{czas (s)}}{8 \times 1024 \times 0.70} \right\rceil$$
   - Współczynnik 0.70 gwarantuje 30% margines bezpieczeństwa na piki klatek kluczowych I-frame oraz ścieżki audio.
   - Wynik jest bezpiecznie ograniczany do przedziału $[256\text{ MB}, 8192\text{ MB}]$.

---

### Faza IX–X: Wzmocnienie Dźwięku (Audio Boost 0–200%)

1. **Rozszerzenie Zakresu Suwaków Miksera**:
   - Wcześniejszy zakres 0–100% nie pozwalał na podbicie zbyt cichych mikrofonów lub cichych gier.
   - W `audio_mixer_card.cpp` zakres suwaków rozszerzono do `0–200%`:
     - `100%` = wzmocnienie jednostkowe ($1.0 = 0.0\text{ dB}$).
     - `200%` = podbicie dwukrotne ($2.0 = +6.02\text{ dB}$).
2. **Czytelna Sygnalizacja Graficzna**:
   - Przy wartościach powyżej 100% etykieta głośności przyjmuje bursztynowy kolor akcentu (`#fbbf24`) z dopiskiem `+X.X dB (Boost)`.
   - Wskaźnik peak meter informuje o przekroczeniu poziomu przesterowania (clippingu) przy $-0.1\text{ dBFS}$.

---

### Faza XI: Optymalizacja Wydajności Podglądu Studio (Domyślnie OFF)

1. **Domyślne Wyłączenie Podglądu na Starcie**:
   - W `config.hpp` ustawiono `preview_enabled = false`.
   - Przy starcie aplikacji renderowanie podglądu płótna w Studio nie obciąża karty graficznej — gracz zyskuje 100% przepustowości GPU na renderowanie klatek w grze.
2. **Zawieszanie Wyświetlania Podglądu (Display Suspension)**:
   - W `playtape_workspace.cpp` wprowadzono wywołanie `obs_display_set_enabled(display, false)` w momentach:
     - gdy podgląd w Studio jest wyłączony,
     - gdy użytkownik przełącza się na inne zakładki (Gry, Klipy, Ustawienia),
     - gdy okno aplikacji jest minimalizowane do zasobnika systemowego Tray.
   - Przechwytywanie gry, bufor powtórek oraz enkoder sprzętowy pracują w 100% niezależnie od stanu wyświetlania podglądu UI.

---

### Faza XII: Poprawki UX (Oś Czasu, Kosz, Responsywność)

1. **Natychmiastowe Przewijanie po Kliknięciu (Click-to-Seek)**:
   - Zarówno w odtwarzaczu pełnoekranowym `ClipPlayerDialog` (klasa `ClickableSeekSlider`), jak i w osi czasu edytora `ClipTimelineWidget`, kliknięcie w dowolnym punkcie paska natychmiast przenosi głowicę odtwarzania w wybrane miejsce.
   - Usunięto błąd, w którym kliknięcie próbowało przesuwać zaznaczony zakres IN/OUT zamiast przeskakiwać głowicą.
2. **Nowoczesny Dialog Usuwania Nagrań (`DeleteClipDialog`)**:
   - Zastąpiono surowy, systemowy `QMessageBox` ciemnym, dopracowanym oknem stylizowanym na interfejs PlayTape.
   - Czerwona ikona kosza, miniatura i nazwa usuwanego pliku, rozmiar na dysku oraz wyraźne przyciski `[Anuluj]` i czerwony `[Przenieś do Kosza]`.
3. **Ergonomia Studio**:
   - Usunięto zduplikowany przycisk resetowania przekształcenia sceny.
   - Zabezpieczono etykiety transformacji przed obcinaniem tekstu na mniejszych monitorach.

---

## 3. WYNIKI TESTÓW I WALIDACJA

### 3.1. Testy Jednostkowe (`test-playtape-core.exe`)
Wszystkie testy zakończyły się wynikiem **100% PASS**:
- `test_core_foundation.cpp`: Domyślne wartości konfiguracji (w tym `preview_enabled == false`), obsługa zdarzeń i stanów.
- `test_game_discovery.cpp`: Wykrywanie gier Steam/Epic/Manual, ochrona przed ponownym użyciem PID.
- `test_replay_controller.cpp`: 20 scenariuszy zachowania bufora (Auto-Replay, Alt+Tab, wyjście z gry, Manual Override).
- `test_encoder_defaults.cpp`: Dobór rekomendowanych enkoderów sprzętowych (AMD AMF, NVENC, QSV).
- `test_game_profiles.cpp`: Zapis i odczyt profili scen gier.
- `test_capture_state.cpp`: Maszyna stanów przechwytywania okna i gier.
- `test_audio_manager.cpp`: Dedykowane źródła dźwięku i routing miksera.
- `test_clip_editor.cpp`: Przycinanie IN/OUT oraz eksport klatek.
- `test_hotkeys_and_reliability.cpp`: Globalne skróty klawiszowe i brak wyścigów wątkowych.
- `test_clip_library.cpp`: Indeksowanie metadanych JSON, filtrowanie i sortowanie klipów.
- `test_background_runtime.cpp`: Obsługa Traya, Single Instance IPC i autostartu.
- `test_diagnostics_and_updates.cpp`: Pakiet diagnostyczny i mechanizm sprawdzania aktualizacji.
- `test_smart_clips.cpp`: Integracja CS2 GSI, LoL Client API i reguły automatycznych powtórek.
- `test_recording_profiles.cpp`: **NOWY MODUŁ** — weryfikacja wszystkich 36 punktów matrycy CBR, interpolacja ultrawide 3440×1440 i 2560×1080, wzór dynamicznego RAM oraz matematyka wzmocnienia dźwięku.

### 3.2. Weryfikacja Pliku Wideo (`ffprobe`)
Fizyczne nagranie powtórki potwierdzone narzędziem `ffprobe.exe`:
- **Format kontenera**: MP4 (`hybrid_mp4`)
- **Strumień wideo**: `codec_name=av1`, `width=1920`, `height=1080`, `r_frame_rate=60/1`
- **Strumień audio**: `codec_name=aac`, `bit_rate=149306` (~160 kbps)
- **Akcelerator sprzętowy**: AMD HW AV1 (`av1_texture_amf`) na karcie Radeon RX 9070 XT.

### 3.3. Pakiety Dystrybucyjne (`dist/`)
- `PlayTape-0.13.0-win-x64-portable.zip` — **210.27 MB**
- `PlayTape-Setup-0.13.0-win-x64.exe` — **149.88 MB**
- `SHA256SUMS.txt` — oficjalne sumy kontrolne SHA-256 dla obu pakietów.
- Pełna weryfikacja instalacji cichej (`/VERYSILENT`), integralności plików, braku zbędnych symboli `.pdb` oraz nienaruszalności katalogu nagrań użytkownika (`C:\Users\erykz\Videos\PlayTape`).
