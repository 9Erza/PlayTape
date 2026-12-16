# PlayTape — Architektura

Mapa kodu: gdzie co jest i jakie zasady obowiązują.

## Warstwy

```
PlayTape.exe  (frontend/ OBS: OBSApp, OBSBasic ukryty jako silnik, kilka haków PlayTape)
   └─ plugin playtape-core (plugins/playtape-core, C++20 + Qt 6)
        ├─ frontend/   okno PlayTape, widoki, dialogi        ← tylko wątek główny Qt
        ├─ core/       serwisy (replay, gry, klipy, audio…)  ← publiczne API na wątku głównym
        ├─ platform/   Win32: procesy gier, autostart, jedna instancja
        └─ logic/      czysta logika bez OBS/Qt/Win32        ← buduje się i testuje na Linuksie
   └─ libobs + wtyczki OBS (win-capture, obs-ffmpeg, enkodery)  ← upstream, nie zmieniamy
```

Zasady:

- **Nowa funkcja → `plugins/playtape-core`.** Pliki OBS w `frontend/` (poza pluginem) tylko, gdy hak przez
  frontend API jest niemożliwy; diff minimalny. Lista zmian względem OBS:
  `git diff --stat 65c320b HEAD -- . ':!plugins/playtape-core' ':!docs'`.
- **Czysta logika → `logic/`** (parsery, matematyka, maszyny stanów). Testy w `logic/tests/test_logic.cpp`,
  uruchamiane w CI na Linuksie z `-Werror` i ASan/UBSan.
- **Plugin i testy linkują jedną bibliotekę** `playtape-core-static`: nowy plik `.cpp` dopisz raz
  w `plugins/playtape-core/CMakeLists.txt`.

## Mapa `plugins/playtape-core/`

| Ścieżka | Zawartość |
|---|---|
| `plugin_main.cpp` | Wejście modułu OBS: `ServiceManager`, tray, okno PlayTape, odzyskiwanie po awarii |
| `playtape-version.cmake` | **Jedyne** źródło wersji (bump: `scripts/bump-version.ps1`) |
| `core/service_manager.*` | Tworzy i uruchamia serwisy w ustalonej kolejności |
| `core/config.*` | `Config`: JSON PlayTape, mutex, `snapshot()`/`update()`, zapis z debounce |
| `core/main_thread.*` | `post_to_main` / `post_to_main_delayed`: jedyna droga z innych wątków do Qt |
| `core/core_text.hpp`, `frontend/tr_text.hpp` | Teksty UI z `data/locale/*.ini` |
| `core/path_utils.hpp` | `to_path` / `to_utf8`: ścieżki UTF-8 ↔ `std::filesystem` |
| `core/replay_controller.*`, `replay_controller_{events,config}.cpp`, `replay_decisions.*`, `replay_models.hpp` | Bufor powtórek: start/stop z sesją gry, zapis, watchdog, długość w `basic.ini` |
| `core/recording_profile.*`, `display_detection.cpp`, `encoder_manager.*`, `obs_profile_migration.*` | Ustawienia nagrywania i enkodera w profilu OBS |
| `core/game_discovery_service.*`, `game_catalog.*`, `game_identity.hpp`, `game_session.hpp`, `xbox_game_manifest.*` | Wykrywanie gier (WinEvent + uzgadnianie w tle), katalogi launcherów |
| `core/game_profile_manager.*`, `game_profile_storage.*`, `game_profile_match.*`, `game_profile.hpp` | Profile przechwytywania per gra |
| `core/capture_state_manager.*`, `capture_state_scene.cpp`, `capture_scene_utils.*` | Maszyna stanów przechwytywania (`tick`), sygnały `hooked/unhooked`; własne źródła w scenie OBS (`_scene`, `ProfileScene`); decyzje w `logic/capture_tick` |
| `core/audio_manager.*` | Kanały audio PlayTape 10–12 i migracja starych źródeł |
| `core/hotkey_manager.*` | Skróty (wywołania z wątku hotkeyów OBS → `post_to_main`) |
| `core/clip_index_manager.*`, `clip_index_{scan,thumbnails,cleanup,recycle}.cpp`, `clip_metadata.*` | Indeks biblioteki (`QSaveFile`); skan i `ffprobe` w tle (`_scan`), miniatury (`_thumbnails`), usuwanie i limit rozmiaru (`_cleanup`), Kosz (`_recycle`, `recycle_bin_accepts()`) |
| `core/clip_export_service.*` | Eksport/przycięcie przez ffmpeg, presety 10/50 MB |
| `core/smart_clip_manager.*`, `smart_clip_scheduler.*`, `highlight_rules.*`, `cs2_gsi_provider.*`, `dota2_gsi_provider.*`, `lol_api_provider.*` | Smart Clips: CS2 i Dota 2 GSI (jeden lokalny serwer z tokenem w `cs2_gsi_provider`, appid 570 → Dota 2), LoL Live Client API |
| `core/notification_manager.*` | Toasty, dźwięki, zasobnik |
| `core/clip_save_pipeline.*` | Potok po zapisie klipu (A-02b): nazwa/folder, rejestracja, znacznik, krótki klip, limit, powiadomienie |
| `core/diagnostics_service.*`, `recording_diagnostics.*`, `diagnostic_bundle_service.*`, `crash_recovery_manager.*`, `logger.*` | Diagnostyka, paczka diagnostyczna, wykrycie awarii |
| `core/release_check.*` | Aktualizacje opt-in, tylko powiadomienie (GitHub Releases) |
| `platform/windows/` | `game_process_monitor`, `autostart_manager`, `single_instance_manager`, `platform_win` |
| `frontend/playtape_main_window.*`, `workspace_window_frame.*`, `window_caption_buttons.*` | Okno PlayTape i własny pasek tytułu (OBSBasic jest ukryty) |
| `frontend/playtape_workspace.*` | Glue: nawigacja, nagłówek, połączenie serwisów z widokami (**nie dodawaj tu widoków**); skróty OBS w `workspace_hotkeys.*`, kreator w `workspace_first_run.cpp`, start (sygnały, flagi `--tab-*`/demo) w `workspace_startup.cpp`, przełączanie klasyczny/PlayTape w `workspace_mode.cpp`, pigułki stanu w `workspace_status.cpp`, zakładki i podgląd Studio w `workspace_navigation.cpp`, sceny i źródła OBS w `workspace_scenes.cpp`, budowa powłoki (szyna, nagłówek, banery) w `workspace_chrome.cpp`, widoki główne i strony ustawień w `workspace_views.cpp`, banery i powiadomienia w `workspace_notifications.cpp`, oszczędzanie (zasobnik, minimalizacja: `minimize_power_save.*`) w `workspace_power_save.cpp` |
| `frontend/views/` | Widoki: `games_view`, `clips_view`, `studio_view` (+ `studio_source_actions`, `studio_scene_dialog`, `selected_source_card`), `recent_clip_card`, `project_links_footer` |
| `frontend/views/settings/` | Strony Ustawień: nagrywanie, dźwięk, aplikacja, skróty, Smart Clips, diagnostyka |
| `frontend/clip_library_widget.*`, `clip_card_widget.*`, `clip_preview_cache.*`, `game_icon_cache.*` | Biblioteka klipów, karty, miniatury |
| `frontend/clip_editor_widget.*`, `clip_timeline_widget.*`, `native_video_player.*`, `clip_player_view.*`, `short_clip_trimmer.*` | Edytor i osadzony odtwarzacz (AP-05a; modalny dialog usunięty) (dekodowanie na wątku roboczym, D3D11VA dla 4K AV1) |
| `frontend/source_properties_dialog.*`, `source_filters_dialog.*` | Właściwości i filtry źródeł OBS w oknie PlayTape |
| `frontend/first_run_wizard.*`, `tray_manager.*`, `overlay_toast.*`, `startup_recovery_window.*`, pozostałe `*_dialog.*` | Kreator, zasobnik, toast nad grą, dialogi |
| `frontend/workspace_theme.*`, `frontend/theme/` | Paleta i QSS (`playtape.qss`, `source_dialog.qss`) |
| `frontend/ui_tour.*` | `--ui-tour <dir>`: zrzuty wszystkich widoków i dialogów bez myszy/klawiatury, galeria `index.html` |
| `core/ui_tour_fixture.*`, `logic/…/ui_tour_fixture.hpp` | UI-02: przykładowe klipy touru (ffmpeg `testsrc2`) i indeks w `%TEMP%\PlayTape-ui-tour-<pid>`, usuwane przy zamknięciu |
| `frontend/obs_frontend_gateway.*`, `foundation_dock.*` | Zdarzenia OBS frontend API, panel diagnostyczny |
| `frontend/composition_doctor.*` | Narzędzie dev, tylko z `PLAYTAPE_DEV_TOOLS` |
| `logic/include/playtape/logic/`, `logic/src/` | Czysta logika: VDF/ACF/Epic, semver, ciąg okna, matematyka nagrywania, aspect-fit, sesja gry, reguły highlightów, plan źródeł, kanały audio, wybór enkodera, presety jakości, eksport/udostępnianie, nazwy klipów, krótkie klipy, limit biblioteki, zaznaczenie, znaczniki, oś czasu, pasek klatek, siatka, grupy dat, własne gry, podsumowanie sesji, parsery JSON/HTTP (CS2 GSI, ffprobe, GitHub Releases), szacunek miejsca na dysku |
| `logic/fuzz/` | libFuzzer dla parserów danych z zewnątrz (`-DPLAYTAPE_LOGIC_FUZZ=ON`, domyślnie wyłączony) |
| `tests/` | `test-playtape-core.exe` (Windows, Qt headless, `set_test_mode(true)`); asercje tylko `PT_CHECK` |
| `data/locale/{en-US,pl-PL}.ini` | Teksty UI (EN i PL dla każdego klucza; `check-locale.py --strict`) |

## Wątki

| Wątek | Kto | Zasada |
|---|---|---|
| Główny Qt | UI, publiczne metody serwisów `core/` | Jedyny, który dotyka widgetów, `QTimer`, frontend API OBS z UI |
| WinEvent hook + uzgadnianie | `GameDiscoveryService`, `game_process_monitor` | Wyniki tylko przez `post_to_main` |
| Hotkeye OBS | `HotkeyManager` | Wyniki tylko przez `post_to_main` |
| Robocze | `ffprobe`/Kosz w `ClipIndexManager`, dekoder w `native_video_player`, ffmpeg eksportu | Bez Qt widgetów; wynik przez `post_to_main` lub sygnał queued |

## Przepływ: gra → klip

1. `GameDiscoveryService` wykrywa grę → sesja (`logic/game_session`) → `CaptureStateManager` ustawia własne źródło.
2. `ReplayController` startuje bufor OBS (długość z `basic.ini`), sygnały `hooked/unhooked` napędzają stan.
3. Skrót zapisu → `ReplayController` zapisuje plik (watchdog) → `core/clip_save_pipeline` (A-02b): zmiana nazwy
   i folder gry, ikona gry (hook z frontendu), rejestracja w `ClipIndexManager` (od razu), `ffprobe` w tle, znacznik
   i krótki klip po analizie, limit biblioteki, toast i dźwięk, sprawdzenie dysku. Workspace pokazuje tylko baner.
4. Wyjście z gry → zatrzymanie bufora (opcjonalny auto-zapis), podsumowanie sesji.

## Decyzje techniczne

- **Bez wstrzykiwania (2026-12-16).** OBS Game Capture nie jest budowany ani pakowany; `game_capture` z zapisanych
  scen staje się `window_capture` (`core/capture_migration.hpp`), nieznana metoda też (nigdy ekran). Pilnuje tego
  `scripts/check_injection.py` (nazwy plików, tabele importów, `SeDebugPrivilege`; wyjątki z uzasadnieniem w skrypcie)
  w `agent-check.ps1`, pakowaniu, instalatorze i `verify-package.ps1`. To kontrola statyczna, nie dowód zachowania.
  Zostają, świadomie: Detours w `win-dll-blocklist.c` (chroni własny proces), sandbox CEF (własne procesy potomne),
  filtr DirectShow virtualcam (PlayTape go nie rejestruje).
- **WGC z OBS, z jedną poprawką.** `libobs-winrt` ustawia `MinUpdateInterval` (1 ms): bez tego Windows oddaje
  klatki rzadziej i nagranie 60 FPS z gry 144 FPS miało ok. 11% powtórzonych (pomiar 2026-12-16, po poprawce 0%).
  Każda klatka jest nadal kopiowana do własnej tekstury (to nie jest zero-copy); własne źródło WGC w pluginie tylko,
  gdy pomiary pokażą taką potrzebę. Pomiary: `scripts/bench/measure_capture.py`.

- **Dekodowanie sprzętowe w odtwarzaczu (PERF-02):** D3D11VA tylko dla AV1 o powierzchni ≥ 2560×1440; ramka wraca do
  CPU i jest skalowana w wątku roboczym. Pomiar 2026-11-29 (klip syntetyczny 4K AV1, Ryzen 7 7800X3D): ładowanie
  201 ms, seek 710 ms; H.264 4K szybciej programowo (64 / 140 ms). `PLAYTAPE_DISABLE_HWDECODE=1` wymusza software,
  `PLAYTAPE_FORCE_HWDECODE=1` sprzęt (diagnostyka). Benchmark: `test-playtape-core.exe --video-benchmark`.
- **Wątki serwisów:** publiczne API `core/` tylko na wątku głównym Qt (R-04).
- **Studio** jest stałym elementem nawigacji (STUDIO-01); podgląd włącza się tylko na czas wizyty.

## Konfiguracja

| Plik | Co | Jak czytać/pisać |
|---|---|---|
| `config.json` modułu (`obs_module_config_path`) | Ustawienia PlayTape | `Config::snapshot()` / `update()` |
| `basic.ini` profilu OBS | Wyjście, wideo, `RecRBTime` | `obs_frontend_get_profile_config()` |
| `user.ini` | Ustawienia użytkownika OBS | `obs_frontend_get_user_config()` |
| `global.ini` | Konfiguracja aplikacji OBS | `App()->GetAppConfig()` |

Nie nadpisuj ustawień użytkownika OBS bez jego akcji (R-05). Uruchomienia deweloperskie zawsze z `--portable`.
