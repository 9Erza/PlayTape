# PlayTape — Architektura Systemu (System Architecture)

> **Aktualizacja 2026-11-27 (M7):** kod PlayTape jest w `plugins/playtape-core/`.
> Czysta logika (parsery, matematyka, sesja gry, reguły highlightów, plan źródeł,
> kanały audio) jest w `plugins/playtape-core/logic/` i buduje się samodzielnie
> (`cmake -S plugins/playtape-core/logic -B build-logic`). Plugin i testy linkują
> jedną bibliotekę `playtape-core-static`. UI jest w `frontend/` i `frontend/views/`
> (strony Ustawień, Gry, Klipy, karta źródła Studio); `playtape_workspace.cpp` jest
> już tylko glue code (~3,6 tys. linii).

## 0. Stan po M7 (2026-11-27)

- **Wątki (R-04):** publiczne metody serwisów są wołane z wątku głównego; zdarzenia
  z wykrywania gier i hotkeyów przechodzą przez `core/main_thread.hpp`
  (`post_to_main` / `post_to_main_delayed`).
- **Konfiguracja (A-02):** `Config` ma mutex, `snapshot()` i `update()` z debounce
  300 ms; zapis przez plik tymczasowy.
- **Replay (R-01/R-02/R-06):** długość bufora trafia do `basic.ini`; watchdog 20 s;
  `restart_with()` czeka na `REPLAY_BUFFER_STOPPED`, robi `ResetVideo`/`ResetOutputs`
  i wznawia bufor z tym samym ownership.
- **Przechwytywanie (C-01/C-03/C-04):** fallback Game → Window po 8 s bez klatek;
  PlayTape zarządza tylko własnymi źródłami; stan napędzają sygnały `hooked/unhooked`
  + timer 1 Hz wyłącznie w grze.
- **Audio (AU-01):** kanały PlayTape to 10/11/12 (poza zakresem OBS 1–6); stare źródła
  z kanałów 1–3 są migrowane przy starcie.
- **Smart Clips (SC-01/SC-02/SC-04):** jeden token GSI, składanie żądań HTTP
  z kawałków, polling LoL tylko w meczu.
- **Aktualizacje (U-01):** auto-aktualizator OBS wyłączony; własny kanał aktualizacji
  jest tylko lokalną atrapą do decyzji DEC-6.
- **Wydania:** `scripts/release.ps1` (paczki, SHA-256, notatki, `gh release`).


## 1. Przegląd Architektury Warstwowej

PlayTape wykorzystuje wielowarstwową architekturę, w której kluczową zasadą jest **separacja odpowiedzialności** oraz **minimalizacja modyfikacji rdzennego silnika libobs**.

```
+--------------------------------------------------------------------------+
|                       PlayTape Presentation Layer                        |
|  +--------------------+  +----------------------+  +------------------+  |
|  |  Foundation Dock   |  | Clip Library & Trim  |  |  Settings & Tray |  |
|  | (Qt 6 Dark/Teal)   |  | (Qt 6 Media Player)  |  | (Status/Hotkeys) |  |
+--------------------------------------------------------------------------+
                                    |
+--------------------------------------------------------------------------+
|                       PlayTape Core Module (playtape-core)               |
|  +---------------------+  +--------------------+  +-------------------+  |
|  | ServiceManager      |  | Config (JSON safe) |  | ObsFrontendGateway|  |
|  | (Lifecycle/Uptime)  |  | (Persistence)      |  | (Event Dispatcher)|  |
|  +---------------------+  +--------------------+  +-------------------+  |
|  | GameDiscoveryService|  | ReplayController   |  | GameCatalog       |  |
|  | (Process Monitoring)|  | (Smart Buffer/Auto)|  | (Steam/Epic/Known)|  |
+--------------------------------------------------------------------------+
                                    |
+--------------------------------------------------------------------------+
|                       OBS Application & Frontend API                     |
|                   (obs-frontend-api, config, locale)                     |
+--------------------------------------------------------------------------+
                                    |
+--------------------------------------------------------------------------+
|                       OBS Core Engine (libobs)                           |
|  +---------------------+  +--------------------+  +-------------------+  |
|  | Graphics Subsystems |  | Video/Audio Mixers |  | Encoders & Muxers |  |
|  | (D3D11 / Vulkan)    |  | (WASAPI, Resample) |  | (AMF, NVENC, QSV) |  |
+--------------------------------------------------------------------------+
                                    |
+--------------------------------------------------------------------------+
|                         Hardware & OS (Windows 11 x64)                   |
+--------------------------------------------------------------------------+
```

---

## 2. Podział Odpowiedzialności i Izolacja Komponentów

### A. Silnik bazowy (`libobs` & wbudowane pluginy OBS)
- **Status zmian**: **Hands-off (brak modyfikacji)**.
- `libobs` jest traktowany jako niezmienna biblioteka wykonawcza (upstream runtime).
- Wykorzystywane podsystemy:
  - `graphics-hook` / `win-capture` do bezinwazyjnego przechwytywania klatek gier DirectX 9/10/11/12, OpenGL i Vulkan.
  - `win-wasapi` do pobierania dźwięku systemowego i mikrofonu z dedykowaną obsługą procesów audio.
  - Enkodery sprzętowe: AMD AMF (`obs-ffmpeg` / `h264_texture_amf`, `h265_texture_amf`, `av1_texture_amf`), NVIDIA NVENC (`obs-nvenc`), Intel QSV (`obs-qsv11`).
  - Mechanizm bufora powtórek (`replay-buffer.c` w `libobs/util` i `obs-outputs`).

### B. Moduł rdzenny PlayTape (`plugins/playtape-core`)
Zaimplementowany w etapach M1-A oraz M1-B jako natywna wtyczka OBS o modularnej strukturze wewnętrznej:

```
plugins/playtape-core/
|-- CMakeLists.txt              # Rejestracja modułu, definicja testów jednostkowych
|-- plugin_main.cpp             # OBS_DECLARE_MODULE, obs_module_load/unload, lifecycle hooki
|-- core/
|   |-- logger.hpp/.cpp         # Sformatowane logowanie diagnostyczne [playtape-core]
|   |-- config.hpp/.cpp         # Trwała konfiguracja JSON (bezpieczny zapis, katalogi)
|   |-- service_manager.hpp/.cpp# Zarządzanie usługami i czasem działania modułu
|   |-- game_identity.hpp/.cpp  # Struktura tożsamości gry i ochrona przed ponownym użyciem PID
|   |-- game_session.hpp        # Maszyna stanów sesji wykrywania gier
|   |-- game_catalog.hpp/.cpp   # Baza znanych gier, parsowanie bibliotek Steam/Epic, wykluczenia
|   |-- game_discovery_service.hpp/.cpp # Orkiestrator sesji, adaptacyjny wątek uzgadniania
|-- frontend/
|   |-- obs_frontend_gateway.hpp/.cpp # Asynchroniczne mostkowanie zdarzeń OBS Frontend API
|   |-- foundation_dock.hpp/.cpp      # Natywny panel Qt 6 (DPI-aware, motyw grafit/turkus)
|-- platform/windows/
|   |-- platform_win.hpp/.cpp   # Pobieranie szczegółów Windows 11 / x64
|   |-- game_process_monitor.hpp/.cpp # Zdarzeniowy nasłuch okien WinEvent Hook (wątek z pętlą MSG)
|-- data/locale/
|   |-- en-US.ini               # Lokalizacja angielska (pełne klucze fundamentu i detekcji gier)
|   |-- pl-PL.ini               # Lokalizacja polska (pełne klucze fundamentu i detekcji gier)
|-- tests/
|   |-- test_core_foundation.cpp# Główny runner testów jednostkowych
|   |-- test_game_discovery.hpp/.cpp # Testy katalogu, wykluczeń, parserów i maszyny stanów
```

### C. Podsystem Inteligentnego Wykrywania Gier (Game Discovery Engine — M1-B)

Podsystem odpowiada za precyzyjne, bezinwazyjne i w 100% bezpieczne dla antycheatów rozpoznawanie uruchomionych gier:

1. **Obserwator Zdarzeń Windows (`GameProcessMonitor`)**:
   - Działa na dedykowanym wątku roboczym z natywną pętlą komunikatów Win32 (`GetMessageW` / `DispatchMessageW`).
   - Rejestruje hak zdarzeniowy `SetWinEventHook(EVENT_SYSTEM_FOREGROUND, ...)` z flagami `WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS`.
   - Zapewnia zero-polling: nie wykonuje żadnych cyklicznych pętli sprawdzania okien ani skanowania procesów podczas normalnej pracy.
   - Wykorzystuje `ms_is_uwp_window` oraz `ms_get_uwp_actual_window` do poprawnego rozwiązywania okien potomnych UWP / Xbox Game Pass wewnątrz `ApplicationFrameHost.exe`.

2. **Bezpieczna Inspekcja Procesu i Ochrona przed Ponownym Wykorzystaniem PID**:
   - Zezwolenia procesu: wyłącznie `PROCESS_QUERY_LIMITED_INFORMATION`.
   - Żadnego `PROCESS_ALL_ACCESS`, wstrzykiwania bibliotek DLL ani skanowania pamięci procesów (zerowe ryzyko ze strony systemów antycheat).
   - Ochrona przed recyklingiem PID (`PID Reuse Protection`): rejestruje znacznik czasu utworzenia procesu `FILETIME` (`creation_time`). Jeżeli system Windows przydzieli zwolniony identyfikator PID innemu procesowi, weryfikacja czasu utworzenia natychmiast wykrywa rozbieżność.

3. **Katalog Gier i Parsery Dostawców (`GameCatalog`)**:
   - **Wbudowane i konfigurowalne wykluczenia**: przeglądarki, powłoka eksploratora, komunikatory, terminale, IDE oraz same interfejsy launcherów (`steam.exe`, `epicgameslauncher.exe`, `battlenet.exe`).
   - **Dostawca Steam**: odczytuje ścieżkę instalacji z rejestru Windows (`HKCU\Software\Valve\Steam`), parsuje plik Valve KeyValues `steamapps/libraryfolders.vdf`, a następnie wszystkie pliki manifestów `steamapps/appmanifest_*.acf`. Mapuje katalogi instalacyjne `steamapps/common/<installdir>` na oficjalne tytuły i numery AppID.
   - **Dostawca Epic Games**: odczytuje manifesty `.item` w `%ProgramData%\Epic\EpicGamesLauncher\Data\Manifests`, mapując `InstallLocation` oraz `LaunchExecutable`. W przypadku braku instalacji Launchera Epic działa w trybie bezpiecznym bez zgłaszania błędów.
   - **Gry własne (Manual)**: obsługa ręcznie zadeklarowanych ścieżek wykonywalnych.

4. **Maszyna Stanów Sesji i Adaptacyjne Uzgadnianie (`GameDiscoveryService`)**:
   - **Stany sesji**: `NotRunning`, `Candidate`, `GameRunningForeground`, `GameRunningBackground`, `GameExited`, `DetectionUnavailable`.
   - **Obsługa Alt+Tab**: przełączenie fokusu z gry na przeglądarkę, eksplorator lub Discorda przełącza stan gry z `GameRunningForeground` na `GameRunningBackground`. **Sesja nie ulega przerwaniu**, a zegar sesji kontynuuje zliczanie.
   - **Powrót do gry**: ponowne wywołanie fokusu natychmiast przywraca stan `GameRunningForeground`.
   - **Adaptacyjny wątek uzgadniania (`Reconciliation Worker`)**: gdy gra jest aktywna, wątek sprawdza stan uchwytu procesu co 1500 ms (`WaitForSingleObject(hProc, 0)`). W przypadku zamknięcia gry w tle natychmiast emitowane jest zdarzenie przejścia do `GameExited` i zakończenia sesji. Gdy żadna gra nie jest aktywna, wątek jest całkowicie uśpiony na zmiennej warunkowej (`std::condition_variable`), generując 0.0% obciążenia CPU.

### D. Podsystem Inteligentnego Bufora Powtórek (Smart Replay Buffer Controller — M1-C)

Podsystem zarządza pracą bufora powtórek OBS w sposób całkowicie bezobsługowy dla gracza:

1. **Orkiestracja i Maszyna Stanów (`ReplayController`)**:
   - Stany: `Disabled`, `Idle`, `Starting`, `Buffering`, `Saving`, `Stopping`, `ExternallyControlled`, `Error`.
   - Zdarzeniowa integracja z `GameDiscoveryService` oraz `ObsFrontendGateway`.
   - Asynchroniczne wywoływanie publicznych metod OBS Frontend API: `obs_frontend_replay_buffer_start()`, `stop()`, `save()`.

2. **Model Własności (`Replay Ownership`) i Zasada Nienaruszalności**:
   - `PlayTapeAuto`: uruchomiony samoczynnie po wykryciu procesu gry (`GameRunningForeground`).
   - `PlayTapeManual`: uruchomiony ręcznie przyciskiem w panelu PlayTape.
   - `ExternalOrUser`: uruchomiony poza PlayTape (np. standardowy interfejs OBS, transmisja, zewnętrzny skrót).
   - **Reguła bezpieczeństwa**: PlayTape nigdy nie zatrzymuje bufora o własności `ExternalOrUser` po wyjściu z gry.

3. **Bezpieczne Wstrzymanie Ręczne (`Manual Override`)**:
   - Zatrzymanie bufora przez użytkownika podczas aktywnej gry zapobiega pętli samoczynnych restartów w ramach tej samej sesji gry.
   - Flaga resetuje się dopiero po zakończeniu procesu gry lub ponownym ręcznym uruchomieniu.

4. **Kolejkowanie Poleceń i Ochrona Zapisu (`Command Queue & Debouncing`)**:
   - Zabezpieczenie przed jednoczesnym zapisem: kolejne żądania zapisu w stanie `Saving` są odrzucane.
   - Zatrzymanie zażądane w trakcie zapisu jest odkładane (`deferred_stop`) i wykonywane po ukończeniu zapisu pliku.
   - Sprawdzanie i weryfikacja pliku klipu na dysku (ścieżka, istnienie, rozmiar w bajtach, formatowanie daty).

5. **Inspekcja Źródeł Sceny (`Scene Capture Source Inspection`)**:
   - Tryb tylko do odczytu: sprawdza obecność źródeł `game_capture`, `window_capture`, `monitor_capture` lub syntetycznych (`color_source`).

6. **Natywny Skrót OBS (`obs_hotkey_register_frontend`)**:
   - Zarejestrowany skrót `PlayTape.SaveReplay` ("PlayTape: Save Replay Buffer") widoczny w oficjalnych ustawieniach OBS.

### E. Warstwa Prezentacji (Natywny Frontend Qt 6)
- **Panel diagnostyczny `PlayTape — Foundation`**:
  - Rejestrowany przez `obs_frontend_add_dock_by_id` z identyfikatorem `playtape_foundation`.
  - Dostępny w menu **Docks** oraz jako skrót w menu **Tools**.
  - Odczytuje w czasie rzeczywistym stan silnika: wersję OBS Studio, aktywność nagrywania (z uwzględnieniem pauzy), status bufora powtórek, transmisji na żywo oraz wirtualnej kamery.
  - Motyw wizualny: paleta grafitowa (`#16171a`, `#1e2025`, `#2b2f38`) z akcentem turkusowym (`#00d2c4`) i kolorystycznymi indykatorami statusu (zielony, czerwony, bursztynowy, fioletowy).

---

## 3. Strategia Alokacji Zasobów i Efektywności

1. **Zarządzanie Czasem Procesora (Zero-Polling IDLE)**:
   - Panel aktualizuje dane o statusach **zdarzeniowo** w momencie nadejścia sygnału z `obs_frontend_event_cb`.
   - Lekki zegar aktualizacji czasu (`QTimer`, interwał 1s) uruchamia się **wyłącznie**, gdy panel jest widoczny (`showEvent`).
   - W momencie ukrycia panelu lub jego zamknięcia (`hideEvent`, `QEvent::User + QEvent::Close`) timer jest natychmiast zatrzymywany, redukując narzut modułu do 0.0% CPU.
2. **Bezinwazyjny Przechwyt Obrazu**:
   - Wykorzystanie natywnego haka graficznego OBS (`graphics-hook64.dll`), który przekazuje klatki bezpośrednio w pamięci GPU bez kopiowania przez magistralę PCIe do pamięci RAM CPU (Zero-Copy Texture Sharing).
3. **Izolacja Błędów**:
   - Awarie modułu lub błędy deserializacji JSON nie wpływają na stabilność procesu nagrywania `libobs`.
