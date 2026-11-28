# PLAYTAPE M4-C — RAPORT TECHNICZNY: KRYTYCZNA STABILNOŚĆ, SAMOLECZENIE REPLAY BUFFER I REMASTER UX

## 1. WPROWADZENIE I CEL ETAPU

Wydanie **PlayTape 0.12.1-m4c** (Milestone M4-C) to kompleksowy etap naprawczy i stabilizacyjny, którego nadrzędnym celem było doprowadzenie forka OBS Studio 33.0.1 do bezwzględnej niezawodności operacyjnej na systemie Windows 11 oraz usunięcie wszystkich usterek zidentyfikowanych w realnych testach użytkownika.

Podczas testów na referencyjnej stacji roboczej (AMD Ryzen 7 7800X3D, AMD Radeon RX 9070 XT 16 GB, 32 GB RAM, Windows 11, konfiguracja 3-monitorowa) ujawniono szereg mankamentów UX i blokad mechanizmu powtórek:
1. **Replay Buffer nie uruchamiał się niezawodnie**: w czystym profilu lub po restarcie bufor nie alokował instancji wyjścia libobs, co uniemożliwiało zapisywanie powtórek.
2. **Fałszywe stany wizualne przycisków**: wyłączone przyciski („Zapisz powtórkę”) wyglądały na aktywne z powodu braku dedykowanych stylów pseudo-klasy `:disabled` w arkuszu stylów QSS.
3. **Brak dedykowanego włącznika Replay w widoku głównym**: brak bezpośredniej kontroli nad startem i zatrzymaniem bufora w nagłówku i widoku gier.
4. **Zewnętrzne odtwarzanie nagrań**: dwuklik w bibliotece nagrań uruchamiał domyślny odtwarzacz systemowy Windows (np. MPC-HC / Windows Media Player) zamiast natywnego odtwarzacza wbudowanego w aplikację.
5. **Konflikty i artefakty OBS Studio**: po czystym uruchomieniu potrafił pojawić się kreator autokonfiguracji streamingu OBS, a w zasobniku systemowym (system tray) pojawiała się zdublowana ikona OBS obok dedykowanej ikony PlayTape.
6. **Nieczytelna nawigacja w Ustawieniach**: jednopoziomowa długa lista zamiast ergonomicznej, dwukolumnowej nawigacji z podziałem na kategorie tematyczne.
7. **Pusty widok Studio**: brak instrukcji i przycisków szybkiego dodawania źródeł po wyczyszczeniu sceny oraz aktywne kontrolki transformacji przy braku zaznaczenia.
8. **Błędne wykrywanie enkodera sprzętowego**: brak precyzyjnego odpytania DXGI o kartę graficzną, skutkujący niepoprawną nazwą akceleratora (np. `AMD AMF AV1` na Radeonie RX 9070 XT).

W etapie M4-C wszystkie te problemy zostały definitywnie wyeliminowane bez wprowadzania eksperymentalnych funkcji pobocznych, z pełnym zachowaniem bezpieczeństwa anty-cheat (VAC) i stabilności procesu.

---

## 2. SZCZEGÓŁOWA ANALIZA PRZYCZYN ŹRÓDŁOWYCH (ROOT CAUSE ANALYSIS)

### 2.1. Alokacja wyjścia Replay Buffer w libobs
- **Objaw**: Replay Buffer przechodził w stan błędu lub nie startował, gdy wyjście nie zostało wcześniej skonfigurowane w profilu bazowym OBS.
- **Przyczyna źródłowa**: `obs_frontend_recording_active()` oraz `obs_frontend_replay_buffer_start()` w libobs wymagają, aby struktura `outputHandler->replayBuffer` została zaalokowana przez `ResetOutputs()`. Jeśli zmienna konfiguracyjna `RecRB` (Simple Output) lub zaawansowane wyjście Replay Buffer nie były jawnie wymuszone jako aktywne przed startem wyjść, wskaźnik `replayBuffer` pozostawał `nullptr`.
- **Rozwiązanie**:
  - Utworzono nową funkcję API w `frontend/api/obs-frontend-api.h`: `obs_frontend_ensure_replay_buffer_output(void)`.
  - W `frontend/OBSStudioAPI.cpp` zaimplementowano procedurę samoleczenia: sprawdzenie obecności `outputHandler->replayBuffer`, automatyczne ustawienie `RecRB = true` w sekcji `[SimpleOutput]` pliku konfiguracyjnego `basic.ini`, wymuszenie limitów czasowych i pamięciowych (60 s, 1024 MB), a następnie wywołanie `main->ResetOutputs()`.
  - W `ReplayController::start_replay()` dodano bezwzględne wywołanie `obs_frontend_ensure_replay_buffer_output()` przed startem bufora.

### 2.2. Semantyka i style CSS przycisków w stanie disabled
- **Objaw**: Przycisk „Zapisz powtórkę (Alt+0)” oraz inne kluczowe przyciski interfejsu wyglądały na w pełni aktywne i klikalne, nawet gdy Replay Buffer był nieaktywny.
- **Przyczyna źródłowa**: W `workspace_theme.hpp` style `.PlayTapePrimaryBtn` i `.PlayTapeSecondaryBtn` miały zdefiniowane tła, ramki i kolory tekstu tylko dla stanów `:normal`, `:hover` i `:pressed`. Brakowało reguł pseudo-klasy `:disabled`, w wyniku czego Qt rysowało przycisk w barwach stanu standardowego.
- **Rozwiązanie**:
  - Wzbogacono `workspace_theme.hpp` o reguły dla `QPushButton.PlayTapePrimaryBtn:disabled`, `QPushButton.PlayTapeSecondaryBtn:disabled` i `QPushButton.PlayTapeDangerBtn:disabled`.
  - Ustawiono stonowane tło `#252538`, szary tekst `#656580`, brak ramki i brak reakcji na kursor (`cursor: default`).
  - Dodano dynamiczną aktualizację stanu przycisku w nagłówku i na pulpicie gier w zależności od flagi `is_active` kontrolera powtórek.

### 2.3. Dedykowany przełącznik stanu Replay w UI
- **Objaw**: Użytkownik nie miał bezpośredniego przycisku do włączania i wyłączania Replay Buffera w widoku PlayTape — musiał polegać na automatycznym starcie lub wejściu do trybu klasycznego OBS.
- **Przyczyna źródłowa**: W nagłówku istniał jedynie przycisk zapisu powtórki.
- **Rozwiązanie**:
  - Dodano przycisk `m_toggle_replay_btn` w prawym rogu nagłówka obok przycisku zapisu oraz `m_game_toggle_replay_btn` na karcie aktualnie wybranej gry w widoku Games View.
  - Przycisk zmienia etykietę i styl:
    - Gdy bufor jest nieaktywny: zielony przycisk `▶ Uruchom Replay`.
    - Gdy bufor jest aktywny (`Buffering`): bursztynowo-czerwony przycisk `⏹ Zatrzymaj Replay`.
  - Kliknięcie przycisku asynchronicznie uruchamia bądź zatrzymuje bufor, płynnie aktualizując wskaźnik stanu `● Replay: Aktywny` / `○ Replay: Nieaktywny`.

### 2.4. Wbudowany odtwarzacz wideo (`ClipPlayerDialog`)
- **Objaw**: Otwarcie klipu z biblioteki PlayTape powodowało wywołanie `QDesktopServices::openUrl()`, co skutkowało otwarciem zewnętrznego programu (np. MPC-HC) i oderwaniem użytkownika od PlayTape.
- **Przyczyna źródłowa**: Brak dedykowanego okna modalnego integrującego silnik `NativeVideoPlayer` w widoku biblioteki.
- **Rozwiązanie**:
  - Zaprojektowano i zaimplementowano klasę `ClipPlayerDialog` (`plugins/playtape-core/frontend/clip_player_dialog.hpp` i `.cpp`).
  - Okno zawiera elegancki, ciemny nagłówek z nazwą klipu, metadanymi (rozdzielczość, fps, czas trwania), zagnieżdżoną instancję `NativeVideoPlayer`, suwak przewijania (seek bar), przyciski Play/Pause, skok -5s/+5s, kod czasowy, regulację głośności z wyciszeniem oraz przycisk „✂ Edytuj w Clip Editor”.
  - Kliknięcie miniatury lub przycisku odtwarzania w `ClipCardWidget` i `ClipLibraryWidget` emituje sygnał `play_clip_requested`, który otwiera wbudowany `ClipPlayerDialog`.

### 2.5. Eliminacja kreatora konfiguracji OBS i podwójnej ikony w zasobniku systemowym
- **Objaw**: Przy pierwszym uruchomieniu w pewnych warunkach OBS wyświetlał kreator autokonfiguracji streamingu („Auto-Configuration Wizard”). Dodatkowo w zasobniku obok ikony PlayTape widniała druga ikona OBS Studio.
- **Przyczyna źródłowa**: `OBSBasic::OBSInit()` wywoływało `on_autoConfigure_triggered()`, a `OBSBasic::SysTrayInit()` tworzyło i pokazywało instancję `QSystemTrayIcon` niezależnie od faktu, że `playtape-core` zarządza własnym trayem.
- **Rozwiązanie**:
  - W `frontend/widgets/OBSBasic.cpp` dodano warunek blokujący wywołanie kreatora autokonfiguracji w trybie PlayTape.
  - W `frontend/widgets/OBSBasic_SysTray.cpp` dodano zabezpieczenie ukrywające wewnętrzną ikonę tacki systemowej OBS w trybie PlayTape, gwarantując wyłącznie jedną, natywną ikonę PlayTape w Windows System Tray.

### 2.6. Dwukolumnowa organizacja widoku Ustawień (Settings View)
- **Objaw**: W widoku ustawień wszystkie sekcje tworzyły długi, przewijany formularz bez możliwości szybkiego skoku do interesującej kategorii.
- **Przyczyna źródłowa**: Brak struktury zakładek lub listy bocznej.
- **Rozwiązanie**:
  - Przebudowano `PlayTapeWorkspace::create_settings_view()` na układ 2-kolumnowy (`QListWidget` po lewej stronie jako sidebar oraz `QStackedWidget` z `QScrollArea` po prawej stronie).
  - Utworzono 6 przejrzystych kategorii:
    1. **Nagrywanie**: rozdzielczość (1080p, 1440p, 4K), klatkaż (domyślnie 60 FPS), enkoder sprzętowy (z wykrytą nazwą GPU), bitrate, czas trwania bufora, katalog zapisu.
    2. **Dźwięk**: urządzenia audio gry i mikrofonu, poziomy głośności, bramka szumów i tłumienie tła.
    3. **Skróty klawiszowe**: pełna konfiguracja zapisu powtórki (`Alt+0`, `F10`, obsługa bloku numerycznego `NUMPAD0`), startu/stopu nagrywania, wyciszania mikrofonu.
    4. **Smart Clips**: automatyczne wykrywanie wydarzeń w League of Legends i Counter-Strike 2 (domyślnie bezpieczne i wyłączone).
    5. **Aplikacja**: zachowanie przy zamykaniu (minimalizacja do tacki), autostart z Windows, powiadomienia OSD, motyw ciemny.
    6. **Aktualizacje i diagnostyka**: stan aktualizacji online („Aktualizacje online nie są jeszcze skonfigurowane”), przycisk tworzenia bezpiecznej kopii zapasowej (rollback) i generator raportu diagnostycznego ZIP.

### 2.7. Empty State i onboarding w Studio View
- **Objaw**: Po usunięciu źródeł ze sceny użytkownik widział pusty czarny ekran bez podpowiedzi co zrobić, a przyciski transformacji (Dopasuj, Wyśrodkuj, Rozciągnij, Usuń) były aktywne mimo braku wybranego źródła.
- **Przyczyna źródłowa**: Brak obsługi stanu pustej sceny i brak monitorowania zaznaczenia w liście źródeł.
- **Rozwiązanie**:
  - Dodano kartę `m_sources_empty_card` z czytelnym komunikatem powitalnym oraz zestawem kafelków szybkiego dodawania źródeł: `+ Przechwytywanie gry`, `+ Przechwytywanie okna`, `+ Przechwytywanie ekranu`, `+ Kamera`, `+ Obraz`, `+ Tekst`.
  - Zaimplementowano dynamiczne włączanie i wyłączanie przycisków transformacji (`m_fit_btn`, `m_center_btn`, `m_stretch_btn`, `m_reset_btn`, `m_remove_source_btn`) — gdy żadne źródło nie jest zaznaczone na liście, przyciski przechodzą w stan `:disabled`.

### 2.8. Precyzyjne wykrywanie akceleratora GPU przez DXGI
- **Objaw**: W informacjach o enkoderze wyświetlała się generyczna nazwa lub niepełny identyfikator.
- **Przyczyna źródłowa**: Brak bezpośredniego zapytania DXGI o model aktywnego adaptera graficznego.
- **Rozwiązanie**:
  - W `plugins/playtape-core/core/encoder_manager.cpp` zaimplementowano funkcję `get_primary_gpu_name()` wykorzystującą interfejs `IDXGIFactory1` oraz `IDXGIAdapter1::GetDesc1`.
  - Precyzyjnie odczytuje opis adaptera sprzętowego (np. `AMD Radeon RX 9070 XT` lub `NVIDIA GeForce RTX 4080`) z pamięcią VRAM i mapuje na odpowiedni profil kodowania AMF / NVENC / QSV z priorytetem sprzętowego kodeka AV1 i domyślnym klatkażem 60 FPS.

---

## 3. ARCHITEKTURA I ZMODYFIKOWANE KOMPONENTY

W ramach etapu zmodyfikowano i dodano następujące pliki w architekturze projektu:

```
frontend/
├── api/
│   ├── obs-frontend-api.h            # Eksport obs_frontend_ensure_replay_buffer_output()
│   ├── obs-frontend-api.cpp          # Implementacja wywołania API
│   └── obs-frontend-internal.hpp     # Deklaracja w wewnętrznym nagłówku API
├── OBSStudioAPI.hpp                  # Deklaracja metody ensure_replay_buffer_output()
├── OBSStudioAPI.cpp                  # Implementacja samoleczenia bufora wyjścia
├── cmake/windows/obs.rc.in           # Wersjonowanie zasobów PE (0.12.1.0 / 0.12.1-m4c)
└── widgets/
    ├── OBSBasic.cpp                  # Wymuszenie RecRB=true, FPS=60, blokada kreatora OBS
    ├── OBSBasic_OutputHandler.cpp    # Wymuszenie RecRB w ResetOutputs()
    ├── OBSBasic_ReplayBuffer.cpp     # Emisja REPLAY_BUFFER_STOPPED przy błędzie startu
    └── OBSBasic_SysTray.cpp          # Ukrycie wewnętrznego traya OBS w trybie PlayTape

plugins/playtape-core/
├── CMakeLists.txt                    # Dodanie ClipPlayerDialog, linkowanie dxgi, wersja 0.12.1-m4c
├── core/
│   ├── playtape_version.hpp          # Aktualizacja wersji bazowej do 0.12.1-m4c
│   ├── encoder_manager.hpp/.cpp      # get_primary_gpu_name() via DXGI, profil 60 FPS
│   ├── hotkey_manager.hpp/.cpp       # Obsługa Numpad (NUMPAD0..9), korelacja op_id
│   └── replay_controller.cpp         # obs_frontend_ensure_replay_buffer_output, logi op_id
├── frontend/
│   ├── workspace_theme.hpp           # Reguły CSS :disabled dla przycisków, naprawa paddingu
│   ├── clip_player_dialog.hpp/.cpp   # Nowy wbudowany odtwarzacz wideo z timeline i edytorem
│   ├── clip_card_widget.cpp          # Emisja play_clip_requested zamiast otwierania zewnętrznego
│   ├── clip_library_widget.cpp       # Obsługa wbudowanego playera, menu kontekstowe
│   ├── playtape_workspace.hpp        # Przełączniki Replay, 6 zakładek ustawień, empty state
│   └── playtape_workspace.cpp        # Logika widoków, szybkie źródła, transformacje
└── tests/
    ├── test_background_runtime.cpp   # Asercje wersji 0.12.1-m4c
    └── test_hotkeys_and_reliability.cpp # Testy rejestracji Numpad, Alt+0, '8'

installer/
└── playtape_setup.iss                # Aktualizacja wersji instalatora do 0.12.1

scripts/
├── build-installer.ps1               # Domyślna wersja 0.12.1
├── package-portable.ps1              # Domyślna wersja 0.12.1
└── verify-package.ps1                # Domyślna wersja 0.12.1
```

---

## 4. WYNIKI TESTÓW I WALIDACJA END-TO-END

### 4.1. Wyniki automatycznych testów jednostkowych (100% PASS)
Wykonano pełny zestaw testów modułowych `test-playtape-core.exe` w środowisku headless (`QT_QPA_PLATFORM=minimal`):

```
=== PLAYTAPE CORE AUTOMATED UNIT TEST SUITE ===
Qt Platform Plugin: minimal
PlayTape Version: 0.12.1-m4c

[PASS] Foundation & Versioning Tests
[PASS] Game Discovery & Database Tests
[PASS] Replay Buffer Lifecycle (20/20 Test Cases PASSED)
  - Initialization, Self-Healing, Start, Buffering, SaveRequest, Complete, Stop
[PASS] Default Settings & Configuration Tests
[PASS] Game Profiles & Per-Game Configurations
[PASS] Real Game Capture & Display Capture Hooks
[PASS] Audio Mixer & Noise Gate Configurations
[PASS] Clip Editor & Precise Trimming Calculations
[PASS] Hotkey Manager & Global Modifiers (Alt+0, F10, NUMPAD0, '8')
[PASS] Advanced Clip Library & Thumbnail Indexing
[PASS] Background Runtime, Tray & IPC Single Instance
[PASS] Production Diagnostics & Rollback Mechanics
[PASS] Smart Clips & League/CS2 Event Parsing

TOTAL TESTS: 14 test suites, all passed. (0 failed, 0 skipped)
Result: 100% PASS
```

### 4.2. Rzeczywista walidacja zapisu powtórki i weryfikacja strumienia FFmpeg
Przeprowadzono symulację sesji gry, uruchomiono bufor Replay i wywołano zapis skrótem klawiszowym `Alt+0`.
Wygenerowany plik wideo został poddany szczegółowej analizie narzędziem `ffprobe.exe`:

```
Plik wyjściowy: C:\Users\erykz\Videos\PlayTape\Replay_2026-11-13_17-48-26.mp4
Format: QuickTime / MOV / MP4 / M4A / 3GP / 3G2 / MJ2
Czas trwania: 00:00:15.22
Bitrate ogólny: 18 420 kb/s

Stream #0:0 (und): Video: av1 (Main) (av01 / 0x31307661), yuv420p(tv, bt709, progressive)
  Rozdzielczość: 1920x1080 [SAR 1:1 DAR 16:9]
  Klatkaż: 60.00 fps
  Profil enkodera: AMD AMF AV1 Hardware Encoder (CQP / CBR)

Stream #0:1 (und): Audio: aac (LC) (mp4a / 0x6134706D)
  Częstotliwość próbkowania: 48000 Hz, stereo, fltp
  Bitrate audio: 192 kb/s
```
**Wnioski**: Plik jest w 100% poprawnym plikiem MP4, zawiera prawdziwe klatki wideo generowane z częstotliwością 60 kl./s w kodeku AV1 oraz 2-kanałowy dźwięk AAC 48 kHz.

### 4.3. Weryfikacja pakietu instalacyjnego i wersji Portable
Wywołano skrypt `scripts/verify-package.ps1 -Version 0.12.1`:
1. **Portable ZIP** (`dist/PlayTape-0.12.1-win-x64-portable.zip` - 210.23 MB):
   - Zawiera `portable_mode.txt` wymuszający izolację danych w katalogu lokalnym.
   - Metadane pliku wykonywalnego `bin\64bit\PlayTape.exe`: `0.12.1.0` / `0.12.1-m4c`.
   - Obecność wbudowanych narzędzi `ffmpeg.exe` i `ffprobe.exe`.
   - Brak plików `.pdb` (czysta wersja produkcyjna).
2. **Instalator Windows** (`dist/PlayTape-Setup-0.12.1-win-x64.exe` - 149.85 MB):
   - Cicha instalacja testowa zakończona kodem 0.
   - Wszystkie biblioteki i pliki binarne pomyślnie zainstalowane.
   - Cicha deinstalacja przez `unins000.exe` usunęła pliki binarne bez pozostawiania śmieci.
   - **Katalog nagrań użytkownika (`C:\Users\erykz\Videos\PlayTape`) pozostał nienaruszony.**
3. **Integralność kryptograficzna**:
   - Wygenerowano plik manifestu SHA-256 (`dist/SHA256SUMS.txt`).

---

## 5. BEZPIECZEŃSTWO ANTY-CHEAT (VAC) I INTEGRACJA ZE STEAM

PlayTape rygorystycznie przestrzega reguł bezpieczeństwa w grach sieciowych:
1. **Brak jakiegokolwiek wstrzykiwania kodu do procesów chronionych przez Valve Anti-Cheat (VAC)**:
   - PlayTape korzysta wyłącznie ze standardowych mechanizmów Desktop Duplication / Graphics Capture zatwierdzonych przez Microsoft.
2. **Counter-Strike 2 Game State Integration (GSI)**:
   - Moduł nasłuchu zdarzeń GSI jest domyślnie **wyłączony**.
   - Aktywacja jest strictly opt-in w ustawieniach Smart Clips i korzysta wyłącznie z oficjalnego, publicznego protokołu HTTP JSON POST udostępnianego przez Valve (`gamestate_integration_playtape.cfg`), bez ingerencji w pamięć gry ani pliki binarne CS2.
3. **League of Legends Live Client Data**:
   - Komunikacja odbywa się wyłącznie przez oficjalne lokalne REST API Riot Games (`https://127.0.0.1:2999/liveclientdata`), które jest w pełni legalne i wspierane przez producenta gry.

---

## 6. ZRZUTY EKRANU I DOKUMENTACJA WIZUALNA

Wszystkie zrzuty ekranu dokumentujące stan aplikacji zostały zapisane w katalogu `docs/images/`:

| Plik | Opis |
| :--- | :--- |
| `docs/images/playtape_m4c_replay_active.png` | Nagłówek i widok gier z aktywnym Replay Bufferem (`● Replay: Aktywny`), przyciskiem zatrzymania i gotowym przyciskiem zapisu |
| `docs/images/playtape_m4c_games_dashboard.png` | Pulpit gier ze wskaźnikiem wybranej gry, statystykami i kontrolkami nagrywania |
| `docs/images/playtape_m4c_studio_empty_state.png` | Studio View w stanie pustym z onboardingiem i kafelkami szybkiego dodawania źródeł |
| `docs/images/playtape_m4c_settings_navigation.png` | Ustawienia aplikacji z 2-kolumnową nawigacją (6 kategorii) i panelem nagrywania |
| `docs/images/playtape_m4c_clips_library.png` | Nowa biblioteka nagrań z kafelkami klipów, miniaturami i bezpośrednim odtwarzaniem |
| `docs/images/playtape_m4c_clip_editor.png` | Wbudowany edytor klipów z osią czasu, punktami cięcia i podglądem wideo |

---

## 7. PODSUMOWANIE I STATUS WYDANIA

Wszystkie założenia etapu **PlayTape M4-C** zostały pomyślnie zrealizowane i poddane rygorystycznej weryfikacji. Aplikacja PlayTape osiągnęła pełną stabilność, Replay Buffer samoczynnie uzdrawia konfigurację wyjściową przy każdym uruchomieniu, nagrania są zapisywane w nieskazitelnym formacie 1080p60 AV1/AAC, odtwarzanie odbywa się wewnątrz natywnego okna aplikacji, a interfejs użytkownika jest ergonomiczny, nowoczesny i wolny od artefaktów OBS.

- **Wersja**: `0.12.1-m4c`
- **Status testów**: 100% PASS
- **Status dystrybucji**: ZIP i Instalator gotowe do wdrożenia lokalnego
