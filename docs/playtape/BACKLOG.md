# PlayTape — Backlog zadań dla agentów

> Szczegółowe karty zadań. Kolejność i stan (✅/⬜) są w [`ROADMAP.md`](ROADMAP.md).
> Uzasadnienie każdego zadania jest w [`AUDIT_2026-11-27.md`](AUDIT_2026-11-27.md)
> (identyfikator znaleziska w nawiasie, np. „(R-1)”).
>
> **Format karty:** priorytet · rozmiar (S ≤ 0,5 dnia, M ≤ 2 dni, L > 2 dni — dziel na
> kilka PR-ów) · zależności · pliki · kroki · kryteria akceptacji · testy · test właściciela.
>
> **Zasady wspólne dla każdej karty** (nie powtarzam ich niżej):
> - Jeden task = jedna gałąź = jeden PR (`fix(playtape): R-01 …`, `feat(playtape): …`).
> - Nowa/zmieniona logika ⇒ test w `plugins/playtape-core/tests/` (po T-01 używaj `PT_CHECK`).
> - Każdy nowy tekst UI ⇒ klucz w `en-US.ini` **i** `pl-PL.ini`.
> - Nie ruszaj `libobs*/`, `deps/`, innych pluginów. Zmiany we `frontend/` tylko tam,
>   gdzie karta to wprost mówi, i jak najmniejsze.
> - Jeśli nie możesz skompilować (agent w chmurze), napisz to w PR i wypisz, co
>   właściciel ma zbudować i sprawdzić.
> - Na końcu: odhacz zadanie w `ROADMAP.md` (z linkiem do PR) i dopisz wpis w `STATUS.md`.

---

## M6 — Zaufanie i krytyczne błędy

### T-01 · Testy, które naprawdę testują (T-1)
`P0` · `S` · zależności: brak
- **Pliki:** nowy `plugins/playtape-core/tests/pt_check.hpp`, wszystkie `tests/*.cpp`,
  `tests/test_core_foundation.cpp` (`main`).
- **Kroki:**
  1. `pt_check.hpp`: `inline int &pt_failures()`; makro
     `#define PT_CHECK(cond) do { if (!(cond)) { ++pt_failures(); std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": " #cond "\n"; } } while (0)`.
     Warunek zawsze się wykonuje (także przy `NDEBUG`).
  2. Zamień każde `assert(` na `PT_CHECK(` w `tests/` (mechanicznie). Usuń `#include <cassert>`
     tam, gdzie zbędne.
  3. `main()` na końcu: wypisz `"PlayTape tests: N failures"` i `return pt_failures() == 0 ? 0 : 1;`.
  4. Dodaj w `CMakeLists.txt` dla `test-playtape-core`: `target_compile_options(... PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/UNDEBUG>)`
     tylko jako dodatkowe zabezpieczenie (opcjonalnie).
- **Akceptacja:**
  - [x] `grep -rn "assert(" plugins/playtape-core/tests` zwraca 0 wyników (poza komentarzami).
  - [ ] Celowo zepsuty warunek powoduje kod wyjścia ≠ 0 (sprawdź lokalnie i usuń).
  - [ ] PR wymienia, które testy zaczęły **realnie** padać po zmianie (to oczekiwane);
        każdą porażkę albo naprawić, albo opisać jako nowe zadanie w BACKLOG.
- **Test właściciela:** zbudować i uruchomić `test-playtape-core.exe`, wkleić wynik do PR.

### T-05 · Skrypt spójności lokalizacji (T-5)
`P1` · `S` · zależności: brak · **da się zrobić i uruchomić na Linuksie**
- **Pliki:** nowy `scripts/check-locale.py`, brakujące klucze w `data/locale/*.ini`.
- **Kroki:** skrypt zbiera klucze z `tr_text("…")`, `obs_module_text("…")`, `text("…")` w
  `plugins/playtape-core/**/*.cpp|hpp`, porównuje z `en-US.ini` i `pl-PL.ini`, raportuje:
  brakujące w EN, brakujące w PL, nieużywane, różne zestawy EN≠PL. Kod wyjścia ≠0 przy
  brakach. Dodaj 21 brakujących kluczy (lista: uruchom skrypt).
- **Akceptacja:** [x] `python scripts/check-locale.py` → 0 brakujących; [x] opis w `AGENTS.md` (sekcja Build/test).
- **Test właściciela:** brak.

### U-01 · Wyłączyć auto-aktualizator OBS i „What's New” (U-1)
`P0` · `S` · zależności: brak
- **Pliki:** `frontend/obs-main.cpp` (domyślnie `opt_disable_updater = true` w buildzie
  PlayTape), `frontend/cmake/feature-whatsnew.cmake` lub `CMakePresets.json`
  (`ENABLE_WHATSNEW=OFF` w presecie `windows-x64`), `frontend/OBSApp.cpp`
  (`config_set_default_bool(appConfig, "General", "EnableAutoUpdates", false)`),
  usunąć martwy zapis w `plugins/playtape-core/frontend/playtape_workspace.cpp:445`.
  Sprawdzić, czy `updater.exe` trafia do paczki (`scripts/package-portable.ps1`) — jeśli tak, wykluczyć.
- **Kroki:** jak wyżej; dodać komentarz `// PlayTape:` przy każdej zmianie we `frontend/`.
  Sprawdzić i opisać w PR inne wywołania sieci przy starcie (OAuth Twitch/YouTube/Restream
  `Auth::Load()`, CEF, `RemoteTextThread`) — tylko raport, bez zmian, jeśli nie są aktywne bez logowania.
- **Akceptacja:** [x] `TimedCheckForUpdates` nie może wywołać `CheckForUpdates` w buildzie PlayTape
  (`opt_disable_updater = true` + domyślnie `EnableAutoUpdates=false`);
  [x] `WHATSNEW_ENABLED` niezdefiniowane (`ENABLE_WHATSNEW=false` w presecie `windows-x64`; wymaga ponownego `cmake --preset`);
  [x] menu „Sprawdź aktualizacje” OBS wyłączone (istniejąca ścieżka `IsUpdaterDisabled()`).
  Nie sprawdzono (wymaga Windows): czy `updater.exe` powstaje w buildzie; skrypty pakujące go nie wymieniają.
- **Test właściciela:** `MANUAL_TEST_CHECKLIST.md` → „Cisza sieciowa przy starcie”.

### R-01 · Długość bufora naprawdę stosowana (R-1)
`P0` · `M` · zależności: brak (lepiej po T-01)
- **Pliki:** `core/replay_controller.{hpp,cpp}`, `frontend/playtape_workspace.cpp`
  (`on_settings_duration_changed`, `on_recording_apply_clicked`), `core/capture_state_manager.cpp`
  (log „Deferring…”), `core/recording_profile.cpp` (`calculate_recommended_replay_memory_mb`).
- **Kroki:**
  1. `ReplayController::apply_buffer_length(uint32_t sec)`: zapisuje `SimpleOutput/RecRBTime`,
     `AdvOut/RecRBTime` i `RecRBSize` (z kalkulatora) w `obs_frontend_get_profile_config()`,
     `config_save`. Jeśli bufor nieaktywny → `obs_frontend_ensure_replay_buffer_output()` /
     reset outputów przez `QMetaObject::invokeMethod(main, "ResetOutputs")`. Jeśli aktywny →
     zapamiętaj w `deferred_buffer_length_` i zastosuj w `REPLAY_BUFFER_STOPPED`
     (dziś tylko loguje). Zwraca informację „zastosowano / zastosuję po zatrzymaniu”.
  2. Suwak: debounce 500 ms → `apply_buffer_length`. UI pokazuje „Zmiana zadziała po
     zatrzymaniu bufora” gdy odroczone.
  3. Profil gry: przy przełączeniu profilu, jeśli `profile.replay_seconds > 0` i różni się od
     globalnego → `apply_buffer_length` (odroczone, jeśli bufor aktywny). Ustal i opisz w PR
     priorytet: profil gry > ustawienie globalne.
- **Akceptacja:** [x] zmiana suwaka zmienia `RecRBTime` w `basic.ini` profilu (`ReplayController::apply_buffer_length`;
  test jednostkowy sprawdza logikę w trybie testowym, sam zapis do OBS wymaga testu właściciela);
  [x] odroczona wartość jest stosowana po `STOPPED` (test case 21); [x] brak martwego kodu „Applying deferred…”.
  Priorytet: profil gry (`replay_seconds > 0`) > ustawienie globalne. Uwaga: jeśli OBS odmówi `ResetOutputs`
  (aktywne wyjście), wartość zostaje w `basic.ini` i zadziała przy następnym resecie.
- **Test właściciela:** ustaw 30 s, uruchom grę, zapisz klip → długość ≈30 s; zmień na 90 s
  w trakcie gry → komunikat o odroczeniu; po wyjściu i ponownym wejściu klip ≈90 s.

### R-02 · Watchdog zapisu (R-2)
`P1` · `S` · zależności: brak
- **Pliki:** `core/replay_controller.{hpp,cpp}`, `core/replay_models.hpp`.
- **Kroki:** przy przejściu w `SaveRequested` zapamiętaj czas; sprawdzaj (QTimer single-shot
  na wątku głównym, nie wątek-sleep) po 20 s: jeśli nadal brak `SAVED` → `save_op_state_=Failed`,
  `save_requested_=false`, stan wraca do `Buffering`/`ExternallyControlled`, `last_error` z kluczem
  lokalizacji, powiadomienie o błędzie. Jeśli był `deferred_stop_queued_` → wykonaj stop.
- **Akceptacja:** [x] test: żądanie zapisu bez `SAVED` + symulacja upływu czasu (publiczna `on_save_timeout(generation)`,
  test case 22) → kolejny zapis jest przyjmowany. Timer 20 s (`QTimer::singleShot` na wątku głównym) ustawiany po `obs_frontend_replay_buffer_save`.

### R-03 · Zatrzymanie bufora po wyjściu z gry także przy `Saving`/`Starting` (R-3)
`P1` · `S` · zależności: R-02 (wygodnie)
- **Pliki:** `core/replay_controller.cpp` `handle_game_session_changed`.
- **Kroki:** przy `GameExited`: jeśli `Saving` → ustaw `deferred_stop_queued_` (z grace period po zapisie);
  jeśli `Starting` i `pending_playtape_start_ && !pending_playtape_manual_start_` → traktuj jak `PlayTapeAuto`
  (zatrzymaj po `STARTED`). Ownership: nowe pole `pending_owner_` zamiast dwóch booli.
- **Akceptacja:** [x] Saving (test case 23); [ ] Starting-auto i Starting-manual — zaimplementowane przez flagi
  `pending_playtape_*` (bez nowego pola `pending_owner_`), **bez testu** (do dopisania).

### R-05 · `ensure_replay_buffer_output` nie nadpisuje ustawień (R-5)
`P1` · `S` · zależności: brak · **zmiana we `frontend/`**
- **Pliki:** `frontend/OBSStudioAPI.cpp` `obs_frontend_ensure_replay_buffer_output`.
- **Kroki:** zostaw tylko `RecRB=true` (Simple i Adv) i utworzenie outputu. Wymuszanie
  rozdzielczości/FPS/`RecQuality` usuń. Domyślne wartości są już w
  `OBSBasic::InitBasicConfigDefaults` (dla nowych profili). Jeżeli dla starych profili potrzebna
  migracja (np. `RecQuality=Stream` z czasów sprzed PlayTape), zrób ją **raz** w PlayTape przy
  pierwszym starcie (flaga w configu PlayTape `migrated_obs_defaults_v1`).
- **Akceptacja:** [ ] wybór CBR w ustawieniach PlayTape przeżywa restart bufora;
  [ ] wyjście 1280×720 ustawione przez użytkownika nie jest cofane.

### C-01 · Fallback Game→Window Capture przy aktywnym buforze (C-1)
`P1` · `S` · zależności: brak
- **Pliki:** `core/capture_state_manager.cpp` (`tick`, ~580).
- **Kroki:** zamień warunek `!obs_frontend_replay_buffer_active()` na
  „`ReplayController::instance().save_operation_state()` ≠ `Saving`/`SaveRequested`”.
  Licznik oparty o czas (np. 8 s bez klatek), nie o liczbę ticków (tick zależy od timera UI).
  Po fallbacku zapisz `active_capture_method` w profilu (bez `manual_override`), żeby
  następna sesja od razu użyła WGC; pokaż powiadomienie (klucz lokalizacji).
- **Akceptacja:** [ ] test z `inject_state` / test mode dla: aktywny bufor + brak klatek → fallback;
  zapis w toku → brak fallbacku; `manual_override` → brak fallbacku.
- **Test właściciela:** gra z blokowanym hakiem (np. CS2 bez `-allow_third_party_software`) →
  po kilku sekundach obraz z WGC, klip nie jest czarny.

### C-02 · Escape ciągu okna (C-2)
`P1` · `S` · zależności: brak
- **Pliki:** `core/capture_state_manager.cpp` `format_window_string`, test w `tests/test_capture_state.cpp`.
- **Kroki:** w każdym z pól `title`, `class`, `exe` zamień `#`→`#22`, potem `:`→`#3A`
  (kolejność jak w `libobs/util/windows/window-helpers.c`). Przenieś funkcję do miejsca dostępnego
  dla testów (np. `core/window_string.hpp`, czyste C++).
- **Akceptacja:** [ ] test: tytuł `"Call of Duty®: HQ"` → `"Call of Duty®#3A HQ:Class:cod.exe"`;
  tytuł z `#` poprawnie kodowany.

### SC-01 · Token CS2 GSI (SC-1)
`P1` · `S` · zależności: brak
- **Pliki:** `core/smart_clip_manager.cpp`, `core/cs2_gsi_provider.cpp`, `core/config.cpp`.
- **Kroki:** jeśli `cs2_gsi_auth_token` pusty → wygeneruj losowy (32 znaki hex z
  `QRandomGenerator::system()`), zapisz w configu. Provider i plik `.cfg` zawsze używają tego samego
  tokenu. `is_gsi_config_installed()` → `is_gsi_config_current(port, token)` porównujące treść;
  przy różnicy nadpisz plik. Usuń stałą `"PLAYTAPE_LOCAL_SECURE_TOKEN"`. Pusty token = odrzucaj.
- **Akceptacja:** [ ] testy: pusty token → wygenerowany i zapisany; plik z innym tokenem jest
  aktualizowany; żądanie bez tokenu odrzucone.

### SC-02 · Buforowanie żądań HTTP w GSI (SC-2)
`P1` · `S` · zależności: brak
- **Pliki:** `core/cs2_gsi_provider.{hpp,cpp}`.
- **Kroki:** `QHash<QTcpSocket*, QByteArray>` bufor; parsuj nagłówki, czekaj na pełne
  `Content-Length` (limit np. 1 MB, potem 413 i zamknięcie); timeout gniazda 5 s.
- **Akceptacja:** [ ] test: payload podany w 3 kawałkach → jedno poprawne zdarzenie.

### L-05 · Ścieżki Unicode (L-5)
`P1` · `S` (część A) + `M` (część B) · zależności: brak · **część A zmienia `frontend/`**
- **A (szybka):** w `frontend/cmake/windows/obs.manifest` dodaj w
  `<windowsSettings>` element `<activeCodePage xmlns="http://schemas.microsoft.com/SMI/2019/WindowsSettings">UTF-8</activeCodePage>`.
  Opisz w PR wpływ (cały proces ma ACP=UTF-8; OBS sam używa API szerokich, więc ryzyko niskie).
- **B (docelowa):** `core/path_utils.hpp`: `std::filesystem::path to_path(const std::string &utf8)`
  (`std::u8string`/`u8path`) i `std::string to_utf8(const std::filesystem::path&)`. Zamień
  71 miejsc `path(std::string)` / `fs::exists(std::string)` i `std::ifstream(std::string)` w
  kodzie PlayTape. `CreateFileA` → `CreateFileW`.
- **Akceptacja:** [ ] test z katalogiem `Łódź_ąę/klip.mp4` (tworzonym w temp) dla `ClipIndexManager`,
  `CrashRecoveryManager`, `RecordingDiagnostics::get_free_disk_space_gb`.
- **Test właściciela:** folder nagrań `C:\Test\Nagrania ąćęłńóśźż` → zapis, biblioteka, eksport.

### R-07 · „Automatycznie zapisz klip po zakończeniu gry” (R-7)
`P2` · `S` · zależności: R-03
- **Pliki:** `core/replay_controller.cpp`, `core/config.hpp`.
- **Kroki:** przy `GameExited`, jeśli `auto_save_on_game_exit` i bufor nasz (`PlayTapeAuto/Manual`)
  i `Buffering` → `RequestSaveReplay("game_exit")`, a zatrzymanie po `SAVED` (deferred stop).
  Alternatywa (jeśli właściciel woli): usunąć checkbox. Domyślnie: zaimplementować.
- **Akceptacja:** [ ] test w test mode: exit → save requested → po `SAVED` stop.

### L-05b · Pozostałe konwersje ścieżek (L-5, dopisane przez agenta)
`P2` · `S` · zależności: L-05
- **Pliki:** `core/update_manager.cpp`, `core/diagnostic_bundle_service.cpp`, `core/game_catalog.cpp`,
  `platform/windows/autostart_manager.cpp`, `frontend/playtape_workspace.cpp` (+ `fs::exists(std::string)`
  i `std::ifstream(std::string)` w reszcie `core/`).
- **Kroki:** jak w L-05 część B: `to_path()` zamiast `path(std::string)`, `to_utf8()` zamiast `.string()`,
  API `...W` zamiast `...A`. Manifest UTF-8 (L-05 A) już łagodzi problem w `PlayTape.exe`, ale nie w testach.
- **Akceptacja:** [ ] test z katalogiem z polskimi znakami dla paczki diagnostycznej i weryfikacji SHA-256 aktualizacji.

---

## M7 — Architektura pod autonomiczny rozwój

### R-04 · Jeden wątek dla serwisów rdzenia (R-4, SC-3, A-2)
`P1` · `M` · zależności: T-01
- **Pliki:** `core/game_discovery_service.cpp`, `core/service_manager.cpp`,
  nowy `core/main_thread.hpp`, `core/replay_controller.cpp`, `core/smart_clip_manager.cpp`.
- **Kroki:**
  1. `core/main_thread.hpp`: `void post_to_main(std::function<void()>)` — w produkcji
     `QMetaObject::invokeMethod(qApp, fn, Qt::QueuedConnection)`, w testach wykonanie natychmiast
     (lub kolejka opróżniana przez test).
  2. `GameDiscoveryService::notify_listeners` → każde powiadomienie przez `post_to_main`
     (kopia `GameSessionInfo`). Usuń `sleep_for(1000)` w wątku uzgadniania — zamiast tego
     `post_to_main` z opóźnieniem (`QTimer::singleShot`) dla przejścia `GameExited → NotRunning`.
  3. Zasada w komentarzu nagłówka każdego serwisu: „metody publiczne wołać z wątku głównego”.
     W debugu `Q_ASSERT(QThread::currentThread() == qApp->thread())` w `start_replay`,
     `stop_replay`, `handle_game_session_changed`.
  4. Callback hotkeya OBS (`HotkeyManager::on_obs_hotkey`) też przez `post_to_main`.
- **Akceptacja:** [ ] żaden słuchacz `GameDiscoveryService` nie jest wołany z wątku roboczego
  (test: rejestruje `std::this_thread::get_id()`); [ ] istniejące testy przechodzą.
- **Test właściciela:** start/wyjście z gry 5× z rzędu, Alt+Tab, przełączenie między dwiema grami —
  brak zawieszeń, bufor startuje/zatrzymuje się poprawnie; GSI CS2 odbiera zdarzenia po leniwym starcie.

### A-02 · Bezpieczny `Config` (A-2)
`P1` · `S` · zależności: R-04
- **Pliki:** `core/config.{hpp,cpp}`.
- **Kroki:** `std::mutex`; `ConfigData snapshot() const`; `void update(std::function<void(ConfigData&)>)`
  oznacza „dirty” i planuje zapis z debounce 300 ms na wątku głównym; zapis przez plik tymczasowy +
  rename (`QSaveFile` albo `os_safe_replace`). Stopniowo zastępuj `Config::instance().data().x = …`.
- **Akceptacja:** [ ] test: 100 szybkich `update` → jeden zapis, plik poprawny.

### T-02 · Biblioteka `playtape-logic` kompilowana na Linuksie (T-2)
`P1` · `L` (dziel na PR-y) · zależności: T-01
- **Cel:** agenci w chmurze mogą kompilować i testować logikę.
- **Kroki:**
  1. Katalog `plugins/playtape-core/logic/` (czyste C++20, zero `obs.h`, Win32, Qt Widgets).
     Najpierw przenieś (bez zmiany zachowania): parsery VDF/ACF i Epic `.item` (z `game_catalog.cpp`),
     `format_window_string` (C-02), `highlight_rules`, porównanie wersji (`is_newer_version`),
     `calculate_recommended_replay_memory_mb`, matematykę `apply_aspect_ratio_transform` (jako funkcja
     zwracająca pos/scale), maszynę stanów `GameSessionInfo`.
  2. `plugins/playtape-core/logic/CMakeLists.txt` budowalny samodzielnie:
     `cmake -S plugins/playtape-core/logic -B build-logic && cmake --build build-logic && ctest --test-dir build-logic`.
  3. Testy logiki w `plugins/playtape-core/logic/tests/` z `PT_CHECK`.
  4. Główny plugin linkuje `playtape-logic`.
- **Akceptacja:** [ ] na czystym Ubuntu z `g++-13`/`cmake` powyższe 3 komendy przechodzą (**NOT TESTED**);
  [x] `AGENTS.md` opisuje komendę; [x] build Windows nadal działa (właściciel: pełny build 2026-11-27).
  Zrobione jako T-02a (parsery/semver/ciąg okna) i T-02b (matematyka, sesja, highlight rules, plan źródeł).

### T-03 · Wspólna biblioteka statyczna dla pluginu i testów (T-3)
`P2` · `M` · zależności: T-02
- `add_library(playtape-core-static STATIC …)` z całą listą źródeł; plugin = `plugin_main.cpp` + link;
  `test-playtape-core` linkuje to samo. Koniec z dwiema listami plików.

### T-04 · CI (T-4)
`P2` · `M` · zależności: T-02, decyzja **DEC-4**
- Minimum (bez kosztów): GitHub Actions `ubuntu-latest` — build + testy `playtape-logic` +
  `scripts/check-locale.py`. Plik `.github/workflows/playtape-logic.yml`, tylko na PR i push do `main`,
  `paths: plugins/playtape-core/**, scripts/check-locale.py`.
  **Zrobione (PR #20):** workflow dodany; AGENTS zaktualizowany (dozwolony tylko ten workflow).
  Self-hosted Windows runner: opcjonalny, później (właściciel).

### U-03 · Kod demo za opcją CMake (U-3)
`P2` · `S` · zależności: brak
- `option(PLAYTAPE_DEV_TOOLS "Build PlayTape capture suite and demo flags" OFF)`;
  `capture_suite_m4f3.cpp`, obsługa `--demo-*`, `--capture-suite`, `simulate_update_found_for_demo`
  kompilowane tylko z `PLAYTAPE_DEV_TOOLS`. `scripts/run-capture-suite-supervised.ps1` dokumentuje,
  że wymaga tej opcji.
- **Akceptacja:** [ ] build bez opcji nie zawiera symbolu `run_capture_suite`.

### E-03 · Jedno źródło wersji (E-3)
`P2` · `S` · zależności: brak
- `PLAYTAPE_VERSION` raz w `plugins/playtape-core/CMakeLists.txt` → `configure_file` dla
  `playtape_version.hpp` i przekazanie do `obs.rc.in`; skrypt `scripts/bump-version.ps1 -Version x.y.z`
  aktualizujący `installer/playtape_setup.iss` i domyślne wartości w `scripts/*.ps1`.
  Usuń `curr_build = 110` z `update_manager.cpp`.
- **Akceptacja:** [ ] `grep -rn "0.18.2"` pokazuje wersję tylko w CMake i (generowanych) plikach skryptem.

### A-01 · Podział `PlayTapeWorkspace` (A-1)
`P1` · `L` → seria PR-ów A-01a…A-01e · zależności: T-01; najlepiej po I-01 dla danego widoku
- **Zasada:** czysty refactor bez zmiany wyglądu i zachowania. Każdy PR ≤ ~1 500 linii różnicy.
- **A-01a** `frontend/views/settings/*.cpp` — strony: Nagrywanie, Dźwięk, Skróty, Smart Clips,
  Aplikacja, Aktualizacje i diagnostyka (każda klasa `QWidget` z własnymi slotami).
  **A-01a1 (zrobione):** `diagnostics_page.{hpp,cpp}` i `audio_page.{hpp,cpp}` + wspólny
  `frontend/tr_text.hpp`. **A-01a2 (zrobione):** `application_page`, `hotkeys_page`,
  `smart_clips_page`. **A-01a3 (zrobione):** `recording_page` (parametry + folder).
  `playtape_workspace.cpp`: 6 100 → 4 574 linii.
- **A-01b** `frontend/views/clips_view.cpp` (opakowanie `ClipLibraryWidget` + edytor).
  **Zrobione (PR #7):** `ClipsView` opakowuje bibliotekę i przekazuje sygnały edycji/odtwarzania.
- **A-01c** `frontend/views/games_view.cpp`.
  **A-01c1 (zrobione, PR #8):** karta „Ostatnio Zapisana Powtórka” → `RecentClipCard`
  (`refresh()`, sygnały odtwarzania/edycji, miniatura i folder). **A-01c (zrobione, PR #9):**
  cały widok Gier → `GamesView` (karta aktywnej gry, dashboard, puste stany, demo hooki).
- **A-01d** `frontend/views/studio_view.cpp` (logika przenoszenia `canvasEditor`).
  **A-01d1 (zrobione, PR #10):** karta zaznaczonego źródła → `SelectedSourceCard`
  (labelki, transformacje, właściwości/filtry).
  **A-01d2 (zrobione, [PR #86](https://github.com/9Erza/PlayTape/pull/86)):** płótno, panel boczny
  i pasek profilu → `StudioView`. Zrzuty przed i po są identyczne w 1280×720 i 1920×1080.
  **A-01d3 (zrobione, [PR #87](https://github.com/9Erza/PlayTape/pull/87)):** akcje dodawania, edycji
  i przekształceń źródła są w `StudioView`. Workspace ma 2 984 linie i koordynuje zdarzenia OBS.
- **A-01e (zrobione, [PR #88](https://github.com/9Erza/PlayTape/pull/88)):** osadzony
  `frontend/theme/playtape.qss` z paletą w `workspace_theme.cpp`. Migracja Studio i karty ostatniego klipu
  z inline `setStyleSheet` na selektory `objectName` i właściwości dynamiczne.
- **Akceptacja:** [ ] `playtape_workspace.cpp` < 1 500 linii po całej serii; [ ] zrzuty przed/po
  (właściciel albo capture suite) bez różnic wizualnych poza zamierzonymi.

### R-06 · Poprawne stosowanie ustawień nagrywania (R-6, R-8)
`P2` · `M` · zależności: R-04, R-05
- **Pliki:** `frontend/playtape_workspace.cpp` `on_recording_apply_clicked` (lub strona z A-01a),
  `core/replay_controller.cpp`.
- **Kroki:** `ReplayController::restart_with(std::function<void()> apply)`: zapamiętaj ownership →
  `stop_replay` → czekaj na `REPLAY_BUFFER_STOPPED` (nie stałe 600 ms) → `apply()` → jeśli zmieniono
  wideo: `QMetaObject::invokeMethod(main, "ResetVideo")` (tylko przy nieaktywnych outputach; sprawdź
  sygnaturę w `OBSBasic`) → `ResetOutputs` → start z tym samym ownership i tylko jeśli gra nadal działa
  (dla `PlayTapeAuto`).
- **Akceptacja:** [ ] zmiana FPS/rozdzielczości działa bez restartu aplikacji (test właściciela);
  [x] bez gry restart nie zostawia bufora na pulpicie (test case 25: po `STOPPED` start tylko gdy gra
  nadal działa dla `PlayTapeAuto`).

### C-03 · Zarządzanie wyłącznie własnymi źródłami (C-3, C-5)
`P1` · `M` · zależności: R-04
- **Pliki:** `core/capture_state_manager.cpp`, `core/game_profile_manager.cpp`.
- **Kroki:** źródła tworzone przez PlayTape dostają w `obs_source_get_private_settings` flagę
  `playtape_managed=true`. `ensure_capture_source_in_scene` szuka tylko takich; cudze źródła
  zostawia (najwyżej loguje ostrzeżenie „w scenie jest też inne źródło przechwytywania”).
  `tick()` patrzy na scenę profilu, nie „bieżącą”.
- **Akceptacja:** [x] test (logika wydzielona do `playtape-logic`, `plan_capture_source`): scena z ręcznym
  `monitor_capture` + profil GameCapture → ręczne źródło zostaje (indeks nie jest wybierany do usunięcia).

### C-04 · Stan przechwytywania zdarzeniowo (C-4, P-2)
`P2` · `M` · zależności: R-04, C-03
- Podłącz `signal_handler` źródła `game_capture` (`hooked`, `unhooked`) i `window_capture`
  (zmiana rozmiaru przez `obs_source_get_width` w timerze **tylko** gdy gra aktywna, np. 1 Hz
  w `CaptureStateManager`, nie w UI). Gdy brak gry → zero timerów.
- **Akceptacja:** [x] `CaptureStateManager` nie zależy od `PlayTapeWorkspace::refresh_status` (usunięte
  wywołanie `tick()`; stan napędzają sygnały źródła + timer 1 Hz uruchamiany tylko dla aktywnej gry);
  [ ] w zasobniku bez gry brak cyklicznych timerów PlayTape (log/licznik w diagnostyce; test właściciela).

### AU-01 · Kanały audio poza zakresem OBS (AU-1)
`P1` · `M` · zależności: R-04 · `[WERYFIKACJA]` przed implementacją
- Najpierw potwierdź problem (właściciel lub analiza `OBSBasic::ResetAudioDevice`/ładowania kolekcji).
- Zmień kanały PlayTape na np. `PLAYTAPE_AUDIO_CH_SYSTEM=10`, `GAME=11`, `MIC=12` (stałe w jednym
  nagłówku); w profilu PlayTape ustaw urządzenia OBS `DesktopAudioDevice1/AuxAudioDevice1` na
  `disabled`, żeby OBS nie dodawał własnych. Migracja: przy starcie wyczyść kanały 1–3, jeśli trzymają
  źródła „PlayTape …”.
- **Akceptacja:** [ ] po otwarciu i zapisaniu ustawień audio w trybie Klasyczny OBS klipy nadal mają
  właściwe ścieżki, mikrofon nie włącza się sam (test właściciela).
  Zaimplementowano: kanały 10/11/12 (`logic/audio_channels.hpp`), migracja źródeł „PlayTape …” z kanałów
  1–3 przy `ensure_sources()`; urządzenia OBS (Desktop/Aux) **nie** są automatycznie wyłączane, żeby nie
  nadpisywać ustawień użytkownika — do decyzji przy teście.

---

## M8 — Pętla „graj → zapisz → udostępnij” (UX)

### UX-01 · Dźwięk potwierdzenia zapisu (UX-1)
`P1` · `S` · zależności: R-02
- **Pliki:** `core/notification_manager.cpp`, nowe `data/sounds/saved.wav`, `error.wav` (krótkie,
  własne lub CC0 — podaj źródło i licencję w PR), config `sound_on_save=true`, `sound_volume`.
- **Kroki:** `QSoundEffect` (Qt Multimedia jest już linkowane) odtwarzany na `SAVED` i na błędzie
  zapisu (R-02). Ustawienia → Aplikacja: przełącznik + głośność + „Testuj”.
- **Akceptacja:** [x] przełącznik działa (`sound_on_save` / `sound_on_error` w Config); [x] klucze EN/PL
  (`PlayTape.Settings.Sound*`); [x] brak dźwięku, gdy wyłączony (`NotificationManager::play_*` sprawdza
  config; test mode nie tworzy `QSoundEffect`).
- **Test właściciela:** słychać dźwięk w grze pełnoekranowej po skrócie (UX-01 w `MANUAL_TEST_CHECKLIST.md`).

### UX-02 · Kreator pierwszego uruchomienia (UX-2, AU-3, E-1, E-2)
`P1` · `M` · zależności: DEC-1, DEC-2
- 4 kroki (`QDialog` lub strona w workspace): 1) skrót zapisu (z wykrywaniem kolizji z
  `HotkeyManager::check_conflict`); 2) dźwięk: gra (zawsze), mikrofon tak/nie + urządzenie,
  „głosy z Discorda/komunikatora” (= dźwięk systemu, z ostrzeżeniem o AU-2); 3) folder nagrań +
  długość bufora; 4) jakość: Lekki (1080p30), Standard (1080p60), Wysoka (natywna, 60, wyższa
  jakość) + kodek wg DEC-1. Flaga `first_run_completed`. „Pomiń” = rozsądne wartości domyślne.
- **Akceptacja:** [ ] kreator pokazuje się raz; [ ] da się go uruchomić ponownie z Ustawień;
  [ ] wszystkie wybory zapisane i zastosowane (po R-01, R-05).

### E-01 · Domyślny kodek zgodny z odtwarzaczami (E-1)
`P1` · `S` · zależności: **DEC-1**
- **Pliki:** `frontend/widgets/OBSBasic.cpp` `InitBasicConfigDefaults2`,
  `plugins/playtape-core/core/encoder_manager.cpp`, fallback w `on_recording_apply_clicked`.
- Kolejność wg decyzji (rekomendacja: H.264 sprzętowo NVENC/AMF/QSV → x264). AV1/HEVC jako wybór
  w Ustawieniach z opisem zgodności. Sprawdź i popraw ID enkoderów w `EncoderAvailable(...)`
  (porównaj z `obs_enum_encoder_types` / `SIMPLE_ENCODER_*`).
- **Akceptacja:** [ ] test `test_encoder_defaults.cpp` dla kolejności preferencji.

### D-01 · Wykrywanie gier spoza katalogu (D-1)
`P1` · `L` → D-01a, D-01b · zależności: R-04
- **D-01a Heurystyka + akcja w UI:** w `GameProcessMonitor::process_window` zbierz: czy okno pokrywa
  cały monitor (`MonitorFromWindow` + `GetWindowRect`, bez ramki), czy proces ma załadowany
  `d3d11.dll|d3d12.dll|dxgi.dll|vulkan-1.dll|opengl32.dll` (`EnumProcessModulesEx` z
  `PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_VM_READ` — **uwaga anti-cheat**: jeśli otwarcie z
  `PROCESS_VM_READ` jest ryzykowne, użyj tylko kryterium pełnego ekranu + braku na liście wykluczeń).
  `Candidate` spełniający heurystykę przez ≥ 5 s → `GameRunningForeground` ze źródłem
  `GameSource::Heuristic` (nowa wartość). Zakładka Gry przy `Candidate`: przyciski „To gra — nagrywaj”
  (dodaje do gier ręcznych, persystencja w configu) i „Nigdy nie nagrywaj” (wykluczenie w configu).
  Przełącznik w Ustawieniach „Automatycznie wykrywaj nieznane gry (pełny ekran)”.
- **D-01b Dostawcy:** GOG (`HKLM\SOFTWARE\WOW6432Node\GOG.com\Games\*`), EA app
  (`C:\ProgramData\EA Desktop\…` / rejestr `EA Games`), Ubisoft (`HKLM\SOFTWARE\WOW6432Node\Ubisoft\Launcher\Installs\*`),
  Battle.net (`C:\ProgramData\Battle.net\Agent\product.db` jest protobuf — zacznij od znanych exe:
  `Overwatch.exe`, `Diablo IV.exe`, `Wow.exe`, `cod.exe`…), Xbox/MSIX (`PackageFamilyName` procesu przez
  `GetPackageFamilyName`). Parsery w `playtape-logic` (T-02), z testami na próbkach plików.
- **D-01b2 (PR #89):** EA app z rejestru, Battle.net z wpisów deinstalatora i listy znanych plików wykonywalnych,
  Xbox z identyfikatora pakietu i `MicrosoftGame.config`. Syntetyczne testy parserów oraz dopasowania Xbox przechodzą.
- **Akceptacja:** [ ] testy parserów; [ ] gra spoza katalogu w trybie pełnoekranowym startuje bufor
  (test właściciela); [ ] przeglądarka/YouTube na pełnym ekranie **nie** startuje bufora (wykluczenia).

### D-02 · Fałszywe trafienia (D-2, D-3)
`P2` · `S` · zależności: brak
- Lista wykluczonych Steam appid (narzędzia/redist: 228980 Steamworks Common Redistributables,
  431960 Wallpaper Engine, 250820 SteamVR, … — zbierz i opisz źródło), wzorce exe
  (`unitycrashhandler*.exe`, `crashreport*.exe`, `*_launcher.exe` tylko jeśli w katalogu Steam gry obok jest inny exe).
  `javaw.exe` → Minecraft tylko gdy tytuł okna zaczyna się od „Minecraft”. `leagueclientux.exe` →
  nie gra (klient), chyba że użytkownik włączy „nagrywaj lobby”. D-3: UTF-8 nazwy exe.
- **Akceptacja:** [x] testy dopasowań w `test_game_discovery.cpp` (LeagueClientUx wykluczony,
  javaw tylko z tytułem „Minecraft…”, exe narzędzi Steam/wallpaper/crash w wykluczeniach,
  appid 228980/250820/431960 pomijane).

### L-01 · Skan biblioteki w tle (L-1)
`P1` · `M` · zależności: R-04
- `scan_directory` zbiera listę plików szybko (bez ffprobe), dodaje wpisy z flagą
  `probe_pending`, a ffprobe działa w puli wątków (max 2 równolegle), aktualizując wpisy i emitując
  `notify_changed` partiami (np. co 20 plików / 500 ms). Mutex nie jest trzymany podczas ffprobe.
- **Akceptacja:** [ ] test: 200 sztucznych plików — `scan_directory` wraca < 200 ms (z mockiem ffprobe);
  [ ] UI nie zamarza (test właściciela na dużym folderze).

### L-02 · Nazwy plików, foldery per gra, metadane (L-2, L-3, L-4)
`P2` · `M` · zależności: R-04
- Po `SAVED`: zmiana nazwy pliku wg szablonu z ustawień (domyślnie `{game} {YYYY-MM-DD} {HH-mm-ss}`),
  opcjonalnie przeniesienie do `<folder>/<game>/`. Uważaj: plik może być jeszcze otwarty — ponawiaj
  rename do 5× co 200 ms. Indeks: `QSaveFile`. Brak ffprobe → pola „nieznane”, nie fałszywe 1080p60.
  Kategoria „inne” jako klucz lokalizacji, nie polski tekst w danych (migracja istniejących wpisów).
- **Akceptacja:** [ ] testy szablonu nazw (znaki niedozwolone w Windows usuwane); [ ] migracja indeksu.

### L-06 · Eksport „Do udostępnienia” (L-6)
`P2` · `M` · zależności: E-01
- Presety w `ClipExportService`: „Discord (≤10 MB)”, „Discord Nitro / WhatsApp (≤50 MB)”,
  „Wysoka jakość”, „Bez kodowania (szybki)”. Dla limitu rozmiaru: bitrate = (limit·8 / czas) − audio,
  minimalny próg, 720p gdy bitrate za niski; H.264 sprzętowo z fallbackiem `libx264`.
  Po eksporcie: „Pokaż w folderze” + „Kopiuj plik do schowka” (`QMimeData` z URL pliku).
- **Akceptacja:** [ ] test kalkulatora bitrate; [ ] plik 30 s mieści się w limicie (test właściciela).

### UX-07a · Kilka skrótów zapisu o różnej długości (UX-7)
`P2` · `M` · zależności: R-01
- OBS bufor ma jedną długość — zapis „ostatnie 30 s” z bufora 120 s wymaga przycięcia po zapisie
  (`ClipExportService` stream copy od końca). Skróty: „Zapisz pełny bufor”, „Zapisz ostatnie N s”
  (N konfigurowalne). Oryginał po przycięciu usuwany (do Kosza) tylko gdy przycięcie się udało.
- **Akceptacja:** [ ] test logiki wyliczania zakresu; [ ] klucze EN/PL.

### UX-07b · Limit miejsca i automatyczne czyszczenie (UX-7)
`P2` · `M` · zależności: L-02
- Ustawienie „Maksymalny rozmiar biblioteki” (domyślnie wyłączone) — po zapisie, gdy przekroczony,
  najstarsze nie-ulubione klipy idą do **Kosza** (nigdy trwałe usuwanie; reguła 5 `AGENTS.md`).
  Podgląd: „zostanie przeniesionych X klipów”.
- **Akceptacja:** [ ] test wyboru klipów do usunięcia (ulubione nietykalne).

### I-01 · Wszystkie teksty UI w lokalizacji (I-1)
`P1` · `L` → jeden PR na plik · zależności: T-05
- Kolejność: `tray_manager.cpp`, `audio_mixer_card.cpp`, `clip_library_widget.cpp`,
  `clip_card_widget.cpp`, `clip_editor_widget.cpp`, `composition_doctor.cpp`, `about_dialog.cpp`,
  dialogi, potem `playtape_workspace.cpp` (sekcjami), na końcu komunikaty z `core/` (zwracaj klucze
  lub kody błędów, tłumacz w UI).
- Klucze wg schematu `PlayTape.<Obszar>.<Nazwa>`. Rozszerz `check-locale.py` o wykrywanie
  polskich znaków w literałach C++ poza komentarzami i logami (tryb `--strict`).
- **Akceptacja:** [ ] `check-locale.py --strict` → 0 trafień dla zmigrowanych plików;
  [ ] przełączenie OBS na English → brak polskich tekstów (test właściciela).

### UX-03..06 · Dopracowanie układu (UX-3, UX-4, UX-5, UX-6)
`P2` · `M` · zależności: A-01 (dla danego widoku), I-01
- UX-03: zacznij od strony Nagrywanie. Oddziel wartości odczytane z profilu od wersji roboczej. Pasek
  „Niezapisane zmiany” ma pozostać dostępny podczas przewijania. Zastosuj zapisuje wspierane zmiany
  i czyści stan dopiero po powodzeniu. Cofnij wraca do ostatniej zatwierdzonej wersji. Przetestuj
  wejście bez zmian, zmianę i powrót do oryginału, przełączenie karty, błąd zapisu i ponowne otwarcie.
  Opcje stosowane natychmiast nadal działają zgodnie z ich opisem.
- UX-04: przyciski w Studio i mikserze bez stałej szerokości, `QSizePolicy::Preferred`, ikony z
  tooltipem zamiast długich tekstów; sprawdzić 1280×720 i 1366×768.
- UX-05: Gry — wyraźny CTA „Zapisz powtórkę”, skrót jako „kbd” (nie przycisk), kompaktowa karta
  stanu; Klipy — siatka wypełnia szerokość (liczba kolumn z szerokości), data w meta.
- UX-06: „Klasyczny OBS” do Ustawienia → Zaawansowane.
- **Akceptacja:** zrzuty 1280×720 / 1920×1080 dołączone do PR (właściciel lub capture suite z `PLAYTAPE_DEV_TOOLS`).
- **Zrobione (PR #116):** Studio/mikser i siatka Klipów były już gotowe w STUDIO-04/UX-19/L-08a. Ten PR
  domyka Ustawienia: opaque tło stron (koniec „ducha” stopki Nagrywania po przejściu na krótszą stronę),
  16 px dolnego marginesu przewijania i krótsza etykieta „Diagnostyka”/„Diagnostics”. `agent-check.ps1 -Tour`
  GREEN, 52 PNG; zrzuty 1280×720 i 1920×1080 sprawdzone.

### SC-04 · LoL tylko podczas meczu (SC-4)
`P2` · `S` · zależności: R-04
- Start providera LoL, gdy wykryto `League of Legends.exe` (mecz), stop przy `GameExited`.
  Bez pollingu przy samym kliencie.
- **Akceptacja:** [x] test: brak sesji LoL → provider nie działa (`has_lol_session()` false,
  `is_lol_running()` false; start dopiero przy sesji `League of Legends.exe`, stop po `GameExited`).

### AU-02 · Podwójny dźwięk gry (AU-2)
`P2` · `S` · zależności: AU-01
- Gdy włączony dźwięk systemu i gra jest nagrywana osobno: ostrzeżenie w UI + opcja "Nagrywaj
  tylko dźwięk gry i komunikatora" (capture aplikacji Discord jako druga ścieżka procesu zamiast
  całego systemu). Zbadaj, czy `wasapi_process_output_capture` może przechwycić `Discord.exe`.
  **Zrobione (PR #15):** ostrzeżenie w Ustawieniach → Dźwięk (widoczne po włączeniu dźwięku
  systemu). Opcja przechwytywania Discorda: **do weryfikacji**, wymaga decyzji/implementacji.

### A-04 · Studio jako tryb zaawansowany (A-4)
`P2` · `M` · zależności: **DEC-8**, A-01d
- Domyślnie nawigacja: Gry, Klipy, Ustawienia. Studio włączane w Ustawienia → Zaawansowane
  ("Pokaż Studio (sceny i źródła)"). Na zakładce Gry zostaje: metoda przechwytywania, proporcje,
  mały podgląd na żądanie. Nie usuwać kodu Studio - tylko ukryć.
  **Zrobione (PR #21):** `studio_advanced_visible=false` domyślnie, przycisk Studio i F3 ukryte,
  przełącznik w Ustawieniach → Aplikacja. Test właściciela: zachowanie po zmianie.
- **Akceptacja:** [ ] nowa instalacja nie pokazuje Studio; [ ] przełącznik przywraca je bez restartu.

---

## M9 — Lekkość i wydajność (wymaga pomiarów właściciela)

### P-01a · Skrypt pomiaru FPS (P-1)
`P2` · `S` · zależności: brak
- `scripts/measure-fps.ps1`: uruchamia PresentMon (ścieżka jako parametr, bez pobierania z sieci
  bez zgody) dla procesu gry przez N sekund, liczy avg FPS, 1% low, p99 frametime, zapisuje CSV +
  podsumowanie Markdown. Bez fałszowania wyników: skrypt tylko mierzy, nie interpretuje.
  **Zrobione (PR #14):** parametry `-PresentMonPath`, `-ProcessName`, `-Seconds`, `-Label`,
  `-OutputDir`; CSV + Markdown, walidacja braku danych.

### P-01 · Pomiar wpływu na FPS (P-1)
`P1` · **tylko właściciel** · metoda z `M5B_REAL_WORLD_STABILITY.md` (PresentMon/CapFrameX):
CS2 1080p, 3 przebiegi × 60 s: bez PlayTape / PlayTape bufor AV1 / H.264. Wynik (avg FPS, 1% low,
frametime p99) do `STATUS.md`. Agent może przygotować skrypt `scripts/measure-fps.ps1` (P-01a).

### PKG-01 · Higiena paczki: pliki testowe
`P2` · `S` · zależności: C-06
- Paczka zawierała `obs-qsv-test.exe` (0,8 MB), bo filtr pomijał tylko `test-*.exe` i
  `obs-x264-test.exe`; `verify-package.ps1` tego nie sprawdzał.
- **Zrobione (PR #124):** filtr wyklucza każdy `*-test.exe`; verify sprawdza portable ZIP i
  zainstalowane pliki. Świeży staging nie zawiera żadnego `*-test.exe`.
- **Poza zakresem:** `obs64.exe` (9,9 MB) pozostaje do decyzji — nie usuwano go bez potwierdzenia.

### B-01 · Wariant „slim” (B-1)
`P2` · `M` · zależności: **DEC-3**
- Preset CMake `windows-x64-slim`: **CEF zostaje (DEC-3)**, bez opcjonalnych integracji broadcast
  (AJA, DeckLink), VLC, WebSocket/WebRTC, jeśli właściciel je zaakceptuje. Skrypt pakujący z
  parametrem `-Variant slim`; nie zmieniać domyślnej paczki bez decyzji.
  Zmierzyć (właściciel): rozmiar, RAM w idle, czas startu — tabela do `STATUS.md`.
- **Inwentaryzacja 2026-11-29:** [`B01_SLIM_INVENTORY.md`](B01_SLIM_INVENTORY.md) — staging 511,3 MB,
  CEF 359 MB (70%), realny zysk bez CEF ok. 20–30 MB; `obs64.exe` i `obs-qsv-test.exe` do higieny.
  To nie jest decyzja o usunięciu komponentów.

### P-02 · Zero wybudzeń w zasobniku (P-2)
`P3` · `S` · zależności: C-04
- `refresh_timer` zatrzymany, gdy okno ukryte; stan aktualizowany zdarzeniami. Mikser i podgląd już
  są wyłączane. Licznik "wybudzeń/min" w diagnostyce do weryfikacji.
  **Zrobione (PR #16):** timer UI jest zatrzymywany w tray i wznawiany po przywróceniu okna.
  Pomiar wybudzeń: test właściciela.

### PERF-01a · Seek 4K AV1 poza wątkiem UI
`P1` · `M` · zależności: PLAY-01 · **✅ zrobione (PR #132)**
- `NativeVideoPlayer::seek` dekoduje teraz na wątku roboczym; UI dostaje gotową klatkę przez
  sygnały `position_changed`/`frame_rendered`/`seek_finished`. Nowy seek anuluje poprzedni
  (generacja), a `unload()`/zmiana pliku czeka na zakończenie wątku przed zwolnieniem FFmpeg.
- Audio jest resetowane na wątku UI przed seekiem i wznawia się od nowej pozycji; kolejka PCM
  nie jest współdzielona z wątkiem dekodującym.
- **Benchmark 2026-11-29:** 4K AV1 seek 905 ms (bez zmian), ale maksymalna przerwa pętli UI
  podczas seeku spadła z ~0,9 s do **6 ms** (rozdzielczość timera 5 ms). 1080p H.264 35 ms,
  4K H.264 115 ms, 1080p AV1 230 ms - wszystkie z przerwą 6 ms.
- **Testy:** `--video-player-only` i pełny `test-playtape-core` PASS (seeki, kolejne seeki,
  opóźnione audio, EOF, ponowne otwarcie); benchmark bez wzrostu pamięci względem baseline.
- **NOT TESTED:** rzeczywiste przeciąganie suwaka w aplikacji, fizyczne audio i 4K AV1 na
  sprzęcie właściciela (zakaz uruchamiania PlayTape).

### PERF-01b · Dekodowanie odtwarzania poza wątkiem UI
`P1` · `M` · zależności: PERF-01a · **✅ zrobione (PR #133)**
- Demux, dekodowanie wideo i audio oraz skalowanie do rozmiaru podglądu działają na jednym
  wątku roboczym. UI tylko konsumuje ograniczoną kolejkę 3 klatek i maks. 1 s PCM zgodnie
  z zegarem prezentacji; worker czeka na zwolnienie miejsca, bez pętli i odpytywania.
- Ten sam worker obsługuje seek: nowe żądanie unieważnia bieżącą dekodację (generacja),
  czyści kolejki i wznawia dźwięk od nowej pozycji. `unload()`/zmiana pliku czeka na wątek
  przed zwolnieniem FFmpeg.
- **Benchmark 2026-11-29:** max przerwa pętli UI podczas odtwarzania 4K AV1 spadła
  z 56–72 ms do **6–11 ms** (timer 5 ms); 1080p/4K H.264 i 1080p AV1 też 6–7 ms. Seek 4K AV1 ~810 ms
  (bez zmian), pamięć prywatna +627 MB (mniej niż baseline +655 MB).
- **Testy:** pełny `test-playtape-core`, `--video-player-only` (w tym 12 szybkich seeków
  pod rząd), `--studio-layout-only` 100%/125% PASS.
- **NOT TESTED:** rzeczywiste odtwarzanie i przeciąganie w aplikacji, fizyczne audio i 4K AV1
  na sprzęcie właściciela (zakaz uruchamiania PlayTape).

### C-06 · Podpisane binaria hooka OBS (C-6)
`P1` · `M` · zależności: brak · **test właściciela obowiązkowy**
- `scripts/package-portable.ps1` / instalator: podmiana `graphics-hook32/64.dll`,
  `get-graphics-offsets32/64.exe`, `inject-helper32/64.exe` na wersje z oficjalnego wydania
  OBS 33.0.1 (pobranie zipa z GitHub Releases OBS, weryfikacja SHA-256 zapisanego w skrypcie,
  weryfikacja Authenticode `Get-AuthenticodeSignature` = OBS Project). `verify-package.ps1`
  sprawdza podpisy. Atrybucja i licencja bez zmian (GPL, te same źródła).
- **Test właściciela:** CS2 bez `-allow_third_party_software` (tryb zaufany) — czy Game Capture
  łapie obraz; Valorant (Vanguard) — czy nie ma blokady/ostrzeżenia.
- **Zrobione (PR #118):** `scripts/obs-hooks.ps1` przypina SHA-256 archiwum OBS 33.0.1 i sześciu
  plików; `package-portable.ps1` pobiera archiwum do `.deps` (cache), weryfikuje hash, podmienia
  hooki w stagingu i sprawdza Authenticode „OBS Project”. `verify-package.ps1` sprawdza te same
  pliki w portable ZIP i w zainstalowanej aplikacji. Test 2026-11-29:
  `package-portable.ps1` + `build-installer.ps1` + `verify-package.ps1` PASS (ZIP 215,92 MB,
  installer 150,66 MB; oba zawierają podpisane hooki). Test anti-cheat w CS2/Valorant: **NOT TESTED**.

### DEV-02 · Izolowany profil dla testu awarii
`P2` · `S` · zależności: U-04
- `--playtape-test-crash` jest dostępne wyłącznie w buildzie `PLAYTAPE_DEV_TOOLS` i tylko przy
  starcie portable (`--portable` albo marker `portable_mode.txt`). Poza portable flaga jest
  ignorowana i loguje ostrzeżenie, więc nie może zniszczyć normalnego profilu użytkownika.
- **Zrobione (PR #121):** dodana brama `is_portable_launch()`; build release nie zawiera
  stringów `playtape-test-crash` ani `U-04: forcing` (sprawdzone binarnie). Build dev kompiluje się,
  ale uruchomienie wymuszonego crashu w tej sesji jest **NOT TESTED** (zakaz uruchamiania aplikacji).

### U-04 · Filtr wyjątków a crash handler OBS (U-4)
`P2` · `S` · `[WERYFIKACJA]` — wymuszony crash (`--playtape-test-crash` za `PLAYTAPE_DEV_TOOLS`) →
sprawdzić, że powstaje crash log OBS i minidump; poprawić łańcuchowanie filtrów, jeśli nie.
**Zrobione (PR #117):** dodana flaga `--playtape-test-crash` (tylko Windows + dev tools), wymusza
`EXCEPTION_ACCESS_VIOLATION` po 2,5 s. Test 2026-11-29: powstał log OBS
`Crash 2026-11-29 11-22-22.txt` (`c0000005`) i minidump `playtape_crash_19824.dmp` (`MDMP`, 380 840 B);
proces zakończył się przez crash path, bez zawieszenia. Łańcuchowanie nie wymagało poprawki.

---

## M10 — Wydanie publiczne

### REL-01 · Repo publiczne / źródła GPL (B-2) — **DEC-5**
- 2026-12-11: właściciel potwierdził, że `9Erza/PlayTape` jest i ma być publiczne. Przegląd gałęzi, opisów PR i zrzutów:
  brak tokenów i kluczy. Otwarte: źródła i parametry budowy gotowych zależności (Qt, FFmpeg, CEF, …) oraz link do źródeł obok instalatora.
### REL-02 · Podpis kodu instalatora i exe (certyfikat OV/EV lub Azure Trusted Signing) — właściciel
### REL-03 · GitHub Releases + `scripts/release.ps1` (paczki, SHA-256, notatki z `STATUS.md`)
**Zrobione (PR #17):** weryfikacja wersji z `playtape-version.cmake`, build portable + instalator,
`verify-package.ps1`, `SHA256SUMS-<wersja>.txt`, notatki z najnowszego wpisu `STATUS.md`
(lub `-NotesFile`), `gh release create` tylko z `-Publish` (domyślnie draft).
### REL-04 · Aktualizacje „tylko powiadomienie” (U-2)
`P0 przed wydaniem` · `M`
- Usuń atrapę podpisów; `UpdateManager` pyta `https://api.github.com/repos/<owner>/<repo>/releases/latest`
  (raz na start, max raz na 24 h, wyłączalne w Ustawieniach, **domyślnie wyłączone do decyzji DEC-6**),
  porównuje wersję, pokazuje link do strony wydania. Żadnego automatycznego pobierania/instalacji.
  JSON przez `QJsonDocument`.
### REL-05 · README z aktualnymi zrzutami, krótki przewodnik PL/EN, strona „Prywatność” (co aplikacja wysyła: nic)
**Zrobione (PR #18):** `docs/playtape/PRIVACY.md`, linki w README, opis funkcji; zrzuty ekranu
i pełny przewodnik PL/EN — do uzupełnienia przez właściciela.
### REL-06 · Dokumentacja w zgodzie z kodem (A-5): nowe `ARCHITECTURE.md`, poprawki `DEVELOPMENT.md`, zrzuty
**Zrobione (PR #18):** sekcja „Stan po M7” w `ARCHITECTURE.md`, `playtape-logic`/`playtape-core-static`
i `release.ps1` w `DEVELOPMENT.md`; zrzuty — do uzupełnienia.
### REL-07 · Propozycja trybu awaryjnego po 2 kolejnych awariach (U-5)
**Zrobione (PR #18):** `docs/playtape/archive/SAFE_MODE_PROPOSAL.md` (bez implementacji, decyzja właściciela).

### REL-09 · Instalator i spójne wersjonowanie prerelease

Wydanie ma jeden instalator aplikacji, jego sumę SHA-256 i notatki. Sufiks
prerelease jest zgodny w EXE, instalatorze i tagu. Weryfikacja sprawdza
oba narzędzia FFmpeg, metadane EXE i brak plików trybu portable.

### REL-10 · Instalacja na czystym Windowsie

Zainstaluj jako zwykły użytkownik, przejdź kreator w PL i EN, sprawdź menu
Start, zasobnik, aktualizację i deinstalację. Zachowaj nagrania i ustawienia.
Obsłuż nieudane tworzenie katalogu i zapis profilu w kreatorze. Po błędzie
zachowaj poprzednią lokalizację i daj użytkownikowi zmienić wybór.

### REL-11 · Pierwszy klip z zainstalowanej wersji

Potwierdź nagranie z dźwiękiem, zapis powtórki, edycję i działający eksport MP4
oraz rzeczywiste limity 10/50 MB. Wykonaj kontrolowany test błędów źródła i zapisu.
Po enkodowaniu porównaj rozmiar z limitem przed zgłoszeniem sukcesu eksportu.

### REL-12 · Integracja z grami poza instalatorem

Usuń dostęp deinstalatora do Steam i folderu CS2. Działania integracyjne
pozostaw za osobną zgodą użytkownika w aplikacji i sprawdź je na fikcyjnym
katalogu. Nie wykonuj testu na uruchomionym CS2.

### REL-14 · Detekcja Intel Quick Sync w instalatorze

Staging pomijał obs-qsv-test.exe przez filtr nazw testów. Dołącz próbnik obok
PlayTape.exe i zweryfikuj obecność modułu obs-qsv11 oraz start po instalacji.

### REL-15 · Eksport przy braku działającego enkodera sprzętowego

Presety 10 i 50 MB wybrały h264_nvenc bez działającej biblioteki CUDA. FFmpeg
zakończył pracę bez pliku. Ponów eksport programowo po błędzie inicjalizacji
enkodera. Potwierdź oba presety, rozmiar, ścieżki audio/wideo i brak tymczasowych
plików po zakończeniu.

### REL-16 · Sprzętowe nagrywanie w instalatorze i kreatorze

Instalator dołącza próbniki AMD AMF, NVIDIA NVENC i Intel Quick Sync. Kreator
pokazuje sprzętowe H.264 jako wybór dla zgodności, a rekomendacja to AV1, HEVC
lub H.264 według dostępności. Preset Lekka ogranicza wysokość do 720p przy
30 FPS i zachowuje proporcje. Sprawdź faktycznie używany kodek nagrania i
powtórki, obsługę wyboru H.264 i komunikat przy braku sprzętowego enkodera.

### REL-17 · Zintegrowany kandydat pierwszej alfy

Złożyć instalator, archiwum źródeł i sumy z jednego przebiegu. Skrypt wydania
ma weryfikować staging z bieżącą instalacją i odrzucać próbę publikacji bez
pasującego archiwum i manifestu. README i notatki muszą odzwierciedlać faktyczny
stan pobrania. Odbiór w grze, podpis i publiczny dostęp do źródeł są osobnymi bramkami.
- 2026-12-11: notatki, odbiór 15 min i lista brakujących źródeł odświeżone. Paczek jeszcze nie zbudowano: brak
  Inno Setup 6 i archiwum OBS 33.0.1 w `.deps` (instalacja i pobranie wymagają zgody właściciela).

### REL-13 · Kanał alpha i materiały wydania

Rozwiąż komunikaty aktualizacji dla prerelease. Udostępnij bezpośredni link do
podpisanego EXE, kod źródłowy, sumę SHA-256, przewodnik PL/EN i formularz zgłoszeń.
Szczegóły odbioru w [planie pierwszego wydania](INITIAL_RELEASE_PLAN.md).

---

## M6b — Błędy z przeglądu 2026-11-27 (Claude, po PR #1–#21)

Znalezione przy przeglądzie kodu i uruchomieniu aplikacji (`--portable`, zrzuty okna) na Eryk-PC.
Raport: [`REVIEW_2026-11-27.md`](archive/REVIEW_2026-11-27.md). Te zadania mają pierwszeństwo przed M8+.

### E-04 · Wykrywanie enkoderów przed UI i „Zastosuj” (P0)
`P0` · `S` · zależności: brak
- **Problem:** `EncoderManager::detect_encoders()` wywołuje tylko `get_recommended_profile_options()`.
  `best_recommended_encoder()` i `find_best_for_codec()` na niewykrytej liście zwracają `nullopt`, więc
  strona Nagrywanie pokazuje „Enkoder: H.264 (x264)”, a „Zastosuj” zapisuje do OBS **programowy x264**
  na komputerze z AMD/NVIDIA/Intel. Widok Gier pokazuje wtedy zmyślony fallback „AMD AMF AV1”.
- **Pliki:** `core/encoder_manager.{hpp,cpp}`, `core/service_manager.cpp` (lub miejsce inicjalizacji
  po `OBS_FRONTEND_EVENT_FINISHED_LOADING`), `frontend/views/games_view.cpp`,
  `frontend/views/settings/recording_page.cpp`, `tests/test_encoder_defaults.cpp`.
- **Kroki:** 1) `ensure_detected()` (leniwie, wątek główny) wołane z `best_recommended_encoder`,
  `find_best_for_codec`, `available_encoders`; 2) jawne wykrycie przy starcie po załadowaniu OBS;
  3) etykiety pokazują **faktyczny** enkoder z profilu OBS (`SimpleOutput/RecEncoder` lub
  `AdvOut/RecEncoder`), a gdy brak danych — „nieznany”, nigdy zmyśloną nazwę;
  4) `find_best_for_codec` nie może zwrócić enkodera innego kodeka bez informacji (UI ma wiedzieć, że
  wybrany kodek nie jest dostępny sprzętowo).
- **Akceptacja:** [ ] test: świeży `EncoderManager` bez `detect_encoders()` → `best_recommended_encoder()`
  zwraca sprzętowy H.264; [ ] `grep "AMD AMF AV1"` w `frontend/` = 0; [ ] po „Zastosuj” w basic.ini
  `RecEncoder` = `amd`/`nvenc`/`qsv` na sprzęcie z GPU.
- **Test właściciela:** Ustawienia → Nagrywanie → Zastosuj → nagrać klip, MediaInfo: H.264 AMF.

### R-09 · Strona Nagrywanie odczytuje bieżące ustawienia OBS (P0)
`P0` · `S` · zależności: E-04
- **Problem:** combo rozdzielczości, FPS i trybu jakości zawsze startują od wartości domyślnych
  (1080p, 60 FPS, CQP), niezależnie od `basic.ini`. Użytkownik zmienia tylko długość bufora, klika
  „Zastosuj” i po cichu traci własne ustawienia (łamie zasadę „nie nadpisuj ustawień użytkownika”).
  E-04 naprawił już kodek (combo startuje od kodeka faktycznego enkodera).
- **Pliki:** `frontend/views/settings/recording_page.cpp` (nowa `load_from_obs()` wołana w konstruktorze
  i w `refresh_display_settings()`), logika dopasowania wartości do pozycji combo w `logic/` z testem.
- **Kroki:** odczyt `Video/OutputCX/CY`, `FPSCommon`/`FPSType`, `SimpleOutput/RecQuality`/`VBitrate`;
  wybór najbliższej pozycji combo albo dodanie pozycji „Własne: 2560×1440 @ 144”.
- **Akceptacja:** [ ] otwarcie strony i „Zastosuj” bez zmian nie zmienia żadnego klucza w `basic.ini`
  poza długością bufora (test właściciela: porównanie pliku przed/po).

### UX-08 · Zahardkodowany GPU właściciela w UI (P0)
`P0` · `S` · zależności: E-04
- **Problem:** „AMD RX 9070 XT” na sztywno: `games_view.cpp` (badge), `recording_page.cpp`
  (przycisk „Przywróć zalecane (AMD RX 9070 XT)” i komunikat). Każdy użytkownik widzi GPU autora.
- **Kroki:** nazwa z `EncoderManager::get_primary_gpu_name()` (DXGI), skrócona (bez „AMD Radeon”/
  „NVIDIA GeForce” gdy za długa), brak → ukryć badge. Teksty przez `tr_text` z `%1`.
- **Akceptacja:** [ ] `grep -rn "9070" plugins/playtape-core` = 0; [ ] klucze EN/PL.

### UX-09 · Prawdziwe skróty i stan bufora w UI (P1)
`P1` · `S` · zależności: brak
- **Problem:** „Stan bufora: Zatrzymany • Uruchom klawiszem F8” — F8 to *zapis*, przełącznik bufora to
  `Ctrl+Shift+S` (błąd sprzed E-01, E-01 tylko zamienił F10→F8). „(Ostatnie 60s)” na sztywno.
  Trzy różne stany naraz: nagłówek „Replay: Gotowy”, odznaka „Auto-Replay Aktywny”, karta „Zatrzymany”.
  Odznaka skrótu w nagłówku „[Alt+0]” wygląda jak surowy tekst.
- **Kroki:** jedna funkcja `replay_status_text(state, auto_replay, has_game)` w `logic/` (z testem),
  używana przez nagłówek i widok Gier: „Czeka na grę” / „Nagrywa w tle (ostatnie 120 s)” / „Zapisywanie…” /
  „Wyłączony”. Skróty zawsze z `HotkeyManager` (zapis i przełącznik osobno), długość z OBS/Config.
- **Akceptacja:** [ ] test tekstów stanu; [ ] brak literałów `F8`/`F10`/`Alt+0`/`60s` w etykietach widoku Gier.

### A-04b · Studio naprawdę ukryte (P1)
`P1` · `S` · zależności: A-04
- **Problem:** po A-04 Studio jest dalej osiągalne z widoku Gier: „Przejdź do Studio (Scena i Podgląd)”
  (pusty stan), „Edytuj kompozycję w Studio” (karta gry), „Mikser audio” (dashboard) — wszystkie wołają
  `open_studio_requested`. `on_nav_studio_clicked()` nie sprawdza ustawienia.
- **Kroki:** `GamesView::set_studio_available(bool)` ukrywa przyciski Studio; „Mikser audio” otwiera
  Ustawienia → Dźwięk; `on_nav_studio_clicked` i `switch_tab(Studio)` ignorowane, gdy ukryte.
- **Akceptacja:** [ ] przy `studio_advanced_visible=false` brak drogi do Studio w UI; [ ] przełącznik
  w Ustawieniach przywraca przyciski bez restartu.

### AU-03 · Migracja kanałów audio przy każdym starcie (P1)
`P1` · `S` · zależności: AU-01
- **Problem:** log każdego uruchomienia: „removing legacy PlayTape audio source … from OBS channel 2/3 (AU-01)”
  — migracja nie jest trwała (źródła wracają na kanały 2/3 przy ładowaniu kolekcji scen?). Dodatkowo
  `WASAPI: Device '' failed to start (source: PlayTape Game Audio)` — źródło gry tworzone z pustym
  `device_id`, gdy nie ma gry.
- **Kroki:** ustalić, kto przypisuje kanały 2/3 (kolekcja scen OBS zapisuje kanały globalne); zapisać
  flagę migracji w configu i/lub usunąć wpisy `DesktopAudioDevice1/AuxAudioDevice1` z profilu;
  źródło gry tworzyć dopiero przy sesji gry (albo jako `wasapi_process_output_capture` bez urządzenia).
- **Akceptacja:** [ ] drugi start nie loguje migracji; [ ] brak „Device '' failed” w logu bez gry.

### UX-10 · Szybkie poprawki wyglądu (P2)
`P2` · `S` · zależności: brak
- „Zastosuj parametry nagrywania” wygląda jak zwykły tekst (brak klasy przycisku) — zrobić z niego
  główny przycisk. Banner „nieoczekiwane zamknięcie” zajmuje ~80 px nad całą aplikacją, ma ikonę w
  osobnej ramce i 3 przyciski — zamienić na kompaktowy pasek (ikona + tekst + „Szczegóły” + ✕).
- **Akceptacja:** zrzuty przed/po w PR.

### L-07 · Klipy: kategoria gry i miniatury (P2)
`P2` · `M` · zależności: L-01
- **Problem:** klipy z CS2 (scena „PlayTape - Counter-Strike 2”) trafiają do „Inne nagrania”; miniatury
  mają czarne pasy po bokach (16:9 w 4:3 kadrze karty?) i bywają czarne (klatka 0 = czarny ekran).
- **Kroki:** miniatura z klatki ~25% długości (lub pierwsza niebędąca czarną), `KeepAspectRatioByExpanding`
  + przycięcie do karty; przypisanie gry z metadanych zapisu (`ReplayController` zna aktywną grę) zamiast
  zgadywania z nazwy pliku; migracja istniejących wpisów „Inne”, gdy w indeksie jest `game_exe`.
- **Akceptacja:** [ ] test wyboru gry dla klipu; [ ] zrzut biblioteki bez czarnych pasów.

---

## M12 — Jakość premium i QoL (po M6b, równolegle z M8)

Cel: aplikacja, która wygląda i działa jak dopracowany produkt (Medal/ShadowPlay/Outplayed), a nie jak
nakładka na OBS. Każde zadanie kończy się zrzutami ekranu w PR (T-06 to umożliwia agentom).

### T-06 · Automatyczne zrzuty UI dla agentów (`--ui-tour`)
`P1` · `M` · zależności: brak (kod za `PLAYTAPE_DEV_TOOLS` lub flagą wiersza poleceń)
- Argument `--ui-tour <folder>`: po starcie przełącza kolejno widoki (Gry, Klipy, każda strona
  Ustawień, edytor z pierwszym klipem, Studio jeśli widoczne) w rozmiarach 1280×720 i 1920×1080,
  zapisuje `QWidget::grab()` do PNG i zamyka aplikację **czysto** (bez bannera awarii przy następnym
  starcie). Działa z `--portable`.
- **Akceptacja:** [ ] jedno polecenie daje komplet PNG; [ ] `DEVELOPMENT.md` opisuje użycie.

### T-07 · Izolacja testów Windows od gier i danych użytkownika

Test dopasowywania katalogu korzysta z gier wbudowanych i dodanych w teście,
bez skanowania launcherów. Zdarzenia testowe pomijają uchwyty okien, a test
odzyskiwania sesji zapisuje dane wyłącznie w unikalnym katalogu tymczasowym.

### T-05b · Duplikaty kluczy lokalizacji
`P2` · `S` · zależności: T-05
- `PlayTape.Clips.Delete` występuje dwa razy w `en-US.ini` i `pl-PL.ini` z różnymi wartościami („Delete” i „Move to
  Recycle Bin”); OBS bierze jedną z nich. `check-locale.py` ma zgłaszać duplikaty (exit ≠ 0) i trzeba je usunąć.
- **Akceptacja:** [ ] skrypt wykrywa duplikat w pliku testowym; [ ] 0 duplikatów w repo.

### UX-11 · Nowy nagłówek i jeden wskaźnik stanu
`P1` · `M` · zależności: UX-09, A-01e
- Nagłówek: logo, jeden „pill” stanu (kolor + tekst z UX-09), nazwa gry z ikoną, po prawej główny
  przycisk „Zapisz klip” z chipem skrótu (styl `kbd`) i menu ⋮. Usunąć trzy osobne pigułki.
- **Akceptacja:** zrzuty 1280×720 i 1920×1080; brak przycięć tekstu w PL i EN.

### UX-12 · Powiadomienie w grze po zapisie (overlay)
`P1` · `M` · zależności: R-04
- Mały, nieaktywujący się toast (`Qt::Tool | FramelessWindowHint | WindowStaysOnTopHint |
  WindowTransparentForInput`, `WS_EX_NOACTIVATE`) w rogu monitora gry na 2 s: „Klip zapisany · 0:30 · CS2”.
  Nie kradnie fokusu; w exclusive fullscreen nie będzie widoczny — wtedy tylko dźwięk (UX-01).
  Ustawienie: pozycja (4 rogi) / wyłączone.
- **Akceptacja:** [ ] fokus gry nie zmienia się (test właściciela); [ ] klucze EN/PL.

### UX-13 · Znacznik momentu („bookmark”)
`P2` · `M` · zależności: L-02
- Skrót „Oznacz moment” w trakcie gry zapisuje znacznik czasu; przy zapisie klipu znaczniki z jego zakresu
  trafiają do metadanych i są widoczne na osi edytora (kliknięcie = skok). Bez zapisu klipu — znaczniki
  przepadają po wyjściu z gry (prywatność).
- **Akceptacja:** [ ] test przeliczenia czasu znacznika na pozycję w klipie.

### L-08 · Biblioteka: responsywna siatka i grupowanie
`P1` · `M` · zależności: L-07
- Liczba kolumn z szerokości (min. 260 px karta), bez pustego pasa po prawej; nagłówki grup
  „Dziś / Wczoraj / Wcześniej” lub po grze; ikona gry (z exe przez `SHGetFileInfoW` lub z katalogu Steam);
  licznik i rozmiar per grupa.
- **Akceptacja:** zrzuty przy 1280 i 1920 px; test logiki grupowania dat w `logic/`.

### L-09 · Podgląd po najechaniu na kartę
`P2` · `M` · zależności: L-07
- Ruch myszy po miniaturze wybiera jedną z ośmiu wcześniej wygenerowanych klatek. Biblioteka przygotowuje
  arkusz JPEG podczas wyświetlania wyników, pojedynczym zadaniem w tle. Zmiana zakładki lub ukrycie okna
  zatrzymuje generowanie. Najechanie i przewijanie nie uruchamiają dekodowania.
- **Akceptacja:** [x] test klatek i przywracania miniatury; [x] podgląd w `--ui-tour`; [x] klucz cache
  zmienia się po zmianie pliku.

### L-11 · Brakujące pliki znikają z biblioteki

Po odświeżeniu usuń brakujące pliki z widoków, filtrów i liczników. Zachowaj
metadane w indeksie, aby wróciły po odzyskaniu pliku. Przetestuj usunięcie
poza aplikacją, niedostępny katalog wyjściowy i ponowne odnalezienie pliku.

### L-10 · Szybkie akcje na klipie
`P1` · `S` · zależności: brak
- Menu ⋮ i skróty: „Kopiuj plik” (`QMimeData` z URL — wklejenie w Discordzie wysyła plik),
  przeciąganie karty do innej aplikacji (drag z URL pliku), „Zmień nazwę” w miejscu (F2), „Usuń” do Kosza
  (`SHFileOperationW` z `FOF_ALLOWUNDO`), „Pokaż w folderze”.
- **Akceptacja:** [ ] usuwanie zawsze do Kosza (reguła 5); [ ] klucze EN/PL.

### ED-01 · Edytor: sterowanie klawiaturą i oś czasu
`P1` · `M` · zależności: brak
- Spacja odtwórz/pauza, J/K/L, ←/→ klatka (Shift = 1 s), I/O = początek/koniec, Ctrl+E eksport;
  zoom osi kółkiem myszy; widoczny czas zaznaczenia i szacowany rozmiar wyniku.
- **Akceptacja:** [ ] test mapowania skrótów → akcje (bez widgetów); lista skrótów w tooltipie.

### ED-03 · Pasek klatek (filmstrip) na osi czasu edytora
`P1` · `S` · zależności: —
- Znalezione przy L-01 w logu: ffmpeg dostawał nazwę `frame_%<folder>d.jpg`, bo `QString::arg()` traktował
  `%01` w `frame_%%01d.jpg` jako własny placeholder → oś czasu zawsze pokazywała zastępczy wzór.
- Filtr `fps` dekodował cały klip (wolne dla długich nagrań) i czasem dawał 7 zamiast 8 klatek.
- **Akceptacja:** [x] 8 klatek ze środków kafelków (`logic::filmstrip_seek_times`, test); [x] widoczne w `--ui-tour`.

### ED-02 · Eksport z presetami „Do udostępnienia”
`P1` · `M` · zależności: L-06
- W edytorze wybór presetu (Discord 10 MB / 50 MB / Wysoka / Bez kodowania), szacowany rozmiar na żywo,
  po eksporcie: „Kopiuj plik”, „Pokaż w folderze”. Wybór ścieżek audio (gra / mikrofon).

### S-01 · Podsumowanie sesji po wyjściu z gry
`P2` · `S` · zależności: R-04
- Po `GameExited`: jedno powiadomienie „CS2 · 1 h 12 min · 4 klipy (180 MB)” z akcją „Pokaż klipy”
  (filtr biblioteki na tę grę i dzisiejszą datę). Nic, gdy 0 klipów.

### UX-14 · Tożsamość aplikacji (zero śladów OBS w zwykłym użyciu)
`P1` · `M` · zależności: UX-06
- Przegląd wszystkich okien/dialogów osiągalnych bez trybu zaawansowanego: tytuły, ikony, komunikaty
  OBS (np. dialogi błędów wyjścia, „Profil”, „Kolekcja scen”) — zastąpić własnymi lub ukryć. „Klasyczny OBS”
  tylko w Ustawienia → Zaawansowane (UX-06). Własna ikona w tray, oknie, instalatorze.
- **Akceptacja:** lista sprawdzonych ekranów w PR + zrzuty.

### UX-14b · Okna scen w Studio
`P1` · `S` · część UX-14
- Własne okna tworzenia, zmiany nazwy i potwierdzania usunięcia sceny, w tym walidacja pustych i zajętych nazw.
- Zachowanie cofania operacji w silniku oraz ochrona ostatniej sceny. Zmiana nazwy i usunięcie sprawdzają tożsamość sceny po zamknięciu dialogu.
- Usunięcie jawnego odwołania do OBS z podglądu Studio i skrótu z menu nagłówka. Tryb Classic pozostaje dostępny przez opcje aplikacji.
- **Akceptacja:** zrzuty trzech dialogów, testy walidacji i bezpiecznej akcji domyślnej.

### UX-14c · Informacja o błędzie dodawania kamery lub nakładki
`P1` · `S` · część UX-14
- Kafelki i menu korzystają z tej samej ścieżki dodawania kamery i nakładki URL.
- Brak sceny, niedostępny moduł, błąd inicjalizacji lub pusty adres mają komunikat PlayTape w PL/EN.
  Zmiana sceny w trakcie wpisywania adresu przerywa dodawanie. Anulowanie okna nie wywołuje alarmu.
- **Akceptacja:** niedostępna scena nie powoduje zapisu ani odświeżenia listy, a błąd jest widoczny
  w Studio. Dodanie działającego źródła zachowuje dotychczasową pozycję i domyślne ustawienia.

### UX-14d · Komunikaty o błędach nagrywania i bufora
`P1` · `S` · część UX-14
- W nowoczesnym interfejsie błąd wyjścia pokazuje się w pasku PlayTape z akcją do Nagrywania
  lub Diagnostyki. Gdy okno jest schowane, działa powiadomienie w zasobniku zgodnie z ustawieniami.
- Rozróżnij start, przerwanie, zły folder, brak miejsca i błąd kodowania. Zachowaj szczegóły w logu
  oraz dotychczasowe komunikaty w Classic. Odmowa startu ma wyprowadzić bufor ze stanu uruchamiania.
- **Akceptacja:** test składania komunikatów, zrzuty paska w dwóch rozmiarach, kroki do testu na żywo.

### STUDIO-02 · Czytelne akcje zarządzania scenami
`P1` · `S` · zależności: STUDIO-01, UX-14e
- Przycisk nowej sceny jest ucięty przy 1280×720. Zastosuj czytelny znak plus, opis dostępności
  oraz podpowiedź w PL/EN. Dodaj widoczne wejście do menu zmiany nazwy i usuwania sceny.
- **Akceptacja:** akcje mieszczą się bez obcinania przy 1280×720 i skalowaniu 125%, można je
  uruchomić klawiaturą, a menu nadal chroni ostatnią scenę.

### STUDIO-03 · Czytelny stan wybranego źródła
`P2` · `S` · zależności: STUDIO-02
- Przy 125% Qt karta wybranego źródła ucina stan blokady na końcu wiersza z metadanymi.
- Rozmieść typ, widoczność i blokadę tak, aby wszystkie wartości były czytelne przy 1280×720
  oraz 125% Qt w PL/EN, a przyciski dopasowania, właściwości i filtrów pozostały dostępne.
- **Akceptacja:** zrzuty w obu rozmiarach, ze źródłem zablokowanym i odblokowanym.

### PLAY-01 · Zegar, przewijanie i koniec klipu
P1 · odtwarzacz i edytor
- Zegar monotoniczny, wyczyszczenie audio po przewinięciu, zachowanie danych przy częściowym zapisie i opróżnienie dekodera przy końcu pliku.
- Akceptacja obejmuje klipy syntetyczne AV przy 30, 60, 120 i 240 fps oraz odbiór rzeczywistego odtwarzania w PlayTape.
- **Dopisane w audycie:** `m_audio_pending_start_ms` blokuje odtwarzanie audio przed jego PTS (np. ścieżka
  startująca 600 ms po obrazie), kolejka PCM jest twardo ograniczona także w pętli demuksera,
  a testy pokrywają dwa kolejne seeki, pauzę/wznowienie i ponowne `load()` tego samego pliku.
  `--video-player-only` PASS; rzeczywiste wyjście audio Windows nadal **NOT TESTED**.

### STUDIO-04 · Czytelne Studio bez źródeł
`P2` · `S` · zależności: STUDIO-03
- W świeżym angielskim profilu przy 1280×720 etykieta akcji włączenia podglądu jest ucięta,
  a szybkie akcje dodawania źródeł w pustym panelu nie pokazują tekstu.
- Zapewnij czytelność tych akcji w PL/EN przy 1280×720 i 125% Qt. Zachowaj dodawanie źródeł
  z klawiatury i możliwość uruchomienia podglądu.
- **Akceptacja:** zrzuty świeżego profilu z pustą sceną i wyłączonym podglądem.

### UX-14e · Właściwości i filtry źródeł w stylu PlayTape
`P1` · `S` · część UX-14
- Okna otwierane w nowoczesnym interfejsie używają ikony PlayTape, wspólnej palety,
  widocznego fokusu oraz wyraźnej akcji domyślnej. Zachowują kontrolki zależne od wtyczki,
  podgląd i operacje filtrów. W Classic używają standardowej oprawy.
- **Akceptacja:** zrzuty rzeczywistych okien z prywatnym źródłem testowym i sprawdzenie zasobu QSS.

### UX-14f · Kliknięcie błędu w zasobniku przywraca PlayTape
`P1` · `S` · poprawka UX-14d
- Komunikat o błędzie wyjścia przechodzi przez menedżer powiadomień i zastępuje cel kliknięcia.
- **Akceptacja:** po komunikacie o zapisanym klipie kliknięcie błędu nie otwiera edytora klipu,
  tylko przywraca okno PlayTape. Wyłączenie powiadomień o błędach nie zmienia poprzedniego celu.

### WIN-02 · Start okna i podgląd tylko w sesji Studio
P1 · start Windows, Classic i zasobnik
- Po inicjalizacji używaj jednej decyzji o pokazaniu okna. Start do zasobnika wymaga dostępnej ikony. Przy awarii inicjalizacji pokaż okno awaryjne.
- Podgląd w PlayTape jest opcją bieżącej wizyty w Studio. Skróty i menu używają tej samej ścieżki. Zapisane wartości starszych wersji są ignorowane. Classic korzysta ze swojego stanu podglądu.
- **Dopisane w audycie:** `PlayTapeWorkspace::should_start_hidden(...)` jest czystą funkcją i ma testy
  dla zwykłego startu, Classic, zasobnika, braku ikony i nieudanej inicjalizacji. Wejście do PlayTape
  wyłącza podgląd Classic, żeby nie renderował się ukryty pod workspace. Testy izolowanego widgetu
  przechodzą; faktyczna widoczność okna, tray i przejście Classic: **NOT TESTED** (zakaz uruchamiania aplikacji).
- Akceptacja obejmuje zwykły start, Classic, start do zasobnika, brak ikony, zmianę karty i powrót z zasobnika.

### UX-15 · Skalowanie DPI i klawiatura
`P2` · `M` · zależności: A-01e
- Sprawdzić 100/125/150/200 % (`QT_SCALE_FACTOR` w `--ui-tour`), brak ucinania; kolejność Tab, widoczny
  focus ring, Esc zamyka dialogi, Enter = akcja główna.

### P-03 · Pomiar startu i pamięci w idle
`P2` · `S` · zależności: T-06
- `scripts/measure-idle.ps1`: czas od startu do pokazania okna (log), RAM prywatny po 30 s i po
  zminimalizowaniu do tray, liczba wątków; wynik w Markdown. Bez interpretacji.

---

### UI-01 · Czytelny znacznik checkboxa w ciemnym motywie
`P2` · `S` · zależności: UX-10, UX-14e
- Checkboxy w PlayTape i w oknach Właściwości/Filtry miały po zaznaczeniu jednolite fioletowe pole
  bez checkmarki; wyglądało to jak przełącznik, nie jak zaznaczenie.
- **Zrobione (PR #122):** `checkmark.svg` w zasobie motywu, `image:` w `playtape.qss` i
  `source_dialog.qss`, także dla stanu `:checked:disabled`. Test sprawdza obecność zasobu i QSS.
- **Akceptacja:** zrzut checkboxów w PL/EN przy 1280×720 i 125%; odbiór wizualny aplikacji
  pozostaje **NOT TESTED** (zakaz uruchamiania PlayTape w tej sesji).

### WIN-03a · PlayTape-owned startup recovery window
`P1` · `S` · zależności: WIN-02
- Gdy `PlayTapeWorkspace::initialize` zawiedzie, aplikacja nie może pokazać okna OBS ani jego fallbacku.
  PlayTape pokazuje własne okno odzyskiwania z marką, przyczyną, przyciskiem ponowienia, logami i zamknięciem.
- **Zrobione (PR #125):** `StartupRecoveryWindow` w pluginie; `plugin_main` ustawia `playtapeUiReady`,
  ponowienie robi `teardown` + `initialize`, logi otwierają katalog diagnostyki, zamknięcie kończy proces.
- **Testy:** izolowany widget test (teksty, przyciski, retry, detail); `--studio-layout-only` 0 failures.
  Rzeczywista ścieżka awarii i start okna: **NOT TESTED** (zakaz uruchamiania).
- **Następny krok:** WIN-03b — PlayTape-owned host window dla normalnego startu, bez OBSBasic jako UI.

### WIN-03b · Classic OBS tylko w buildzie deweloperskim
`P1` · `S` · zależności: WIN-02, WIN-03a
- Produkcyjne UI nie może oferować powrotu do klasycznego OBS. `--classic-ui`, hotkey, przycisk
  „Klasyczny OBS”, wybór trybu w Ustawieniach i zapisany `classic_ui` są ignorowane poza
  `PLAYTAPE_DEV_TOOLS`.
- **Zrobione (PR #126):** bramki w `initialize`, rejestracji hotkeya, widoczności przycisku
  i stronie Ustawień. Build release kompiluje się, `--studio-layout-only` 0 failures 100/125.
- **NOT TESTED:** rzeczywisty start, brak okna OBS i ścieżka Classic (zakaz uruchamiania).
- **Następny krok:** WIN-03c — PlayTape-owned host window dla normalnego startu.

### WIN-03c · PlayTape-owned host window
`P1` · `M` · zależności: WIN-03b
- `PlayTapeMainWindow` jest top-levelem produktu: zawiera workspace, tytuł, ikonę, geometrię,
  minimalizację/maksymalizację, tray i zamknięcie. `OBSBasic` pozostaje ukrytym hostem silnika.
- **Zrobione (PR #127):** nowe okno w pluginie, reparent workspace, tray na host, plugin pokazuje
  host zamiast OBS, close przekazuje zamknięcie do silnika, tytuł/geometria/header drag na host.
  Test izolowanego `PlayTapeMainWindow` i `--studio-layout-only` 0 failures 100/125.
- **NOT TESTED:** rzeczywisty start bez okna OBS, tray/close, DPI/Snap/multi-monitor, podgląd
  i zamknięcie przy aktywnym nagraniu (zakaz uruchamiania).
- **Następny krok:** własny pasek tytułu, przeniesienie źródłowych dialogów do PlayTape i odbiór Windows.
### BRAND-02 · Komunikat awarii bez marki OBS
`P2` · `S` · zależności: BRAND-01
- Dialog wymuszonej awarii na Windows nadal mówił „OBS has crashed!” i pokazywał nazwę OBS
  w tytule, mimo że produktem jest PlayTape.
- **Zrobione (PR #128):** treść i tytuł `MessageBoxA` mówią „PlayTape has stopped unexpectedly”;
  ścieżka techniczna logu i atrybucja OBS pozostają bez zmian.
- **NOT TESTED:** rzeczywiste okno awarii (zakaz uruchamiania); kompilacja frontendu PASS.

### WIN-03d · Brak fallbacku okna OBS przy awarii wtyczki
`P1` · `S` · zależności: WIN-03a, WIN-03c
- Gdy PlayTape UI nie zgłosi gotowości (np. wtyczka nie załaduje się), stary fallback pokazywał
  pełne okno OBS. To łamało wymóg, że OBS nie jest widoczny dla użytkownika.
- **Zrobione (PR #129):** po 5 s pojawia się komunikat PlayTape o nieudanej inicjalizacji i aplikacja
  kończy pracę; OBSBasic nigdy nie jest pokazywany w tej ścieżce.
- **NOT TESTED:** rzeczywista awaria wtyczki i okno komunikatu (zakaz uruchamiania); kompilacja
  frontendu PASS.

### WIN-04  PlayTape-owned okno Właściwości źródła
`P1` · `M` · zależności: WIN-03c, UX-14e
- `obs_frontend_open_source_properties` w Studio otwierało dialog OBS (`OBSBasicProperties`)
  z nazwą i wyglądem OBS, mimo że produktem jest PlayTape.
- **Zrobione (PR #130):** `SourcePropertiesDialog` w pluginie: motyw PlayTape, tytuł z nazwą
  źródła, Domyślne/OK/Anuluj oraz `OBSPropertiesView`, więc kontrolki i zachowanie wtyczek źródeł
  działają jak dotąd. Anulowanie przywraca poprzednie ustawienia; źródła z
  `OBS_PROPERTIES_DEFER_UPDATE` są obsłużone tak jak w OBS.
- **Testy:** motyw PlayTape dla nowych nazw obiektów i konstrukcja dialogu bez źródła
  w `--studio-layout-only` (także 125%).
- **NOT TESTED:** rzeczywisty dialog na prawdziwym źródle i ustawienia wtyczek (zakaz uruchamiania).
- **Następny krok:** WIN-05 - okno filtrów źródła zamiast `OBSBasicFilters`.

### WIN-05  PlayTape-owned okno filtrów źródła
`P1` · `M` · zależności: WIN-04
- `obs_frontend_open_source_filters` w Studio otwierało `OBSBasicFilters` z nazwą i wyglądem OBS.
- **Zrobione (PR #131):** `SourceFiltersDialog`: lista filtrów z zaznaczaniem włączony/wyłączony,
  dodawanie filtrów zgodnych ze źródłem (unikalna nazwa), usuwanie z potwierdzeniem, zmiana nazwy
  dwuklikiem, kolejność przez przeciąganie, `Domyślne` oraz panel `OBSPropertiesView` dla wybranego
  filtra, więc kontrolki wtyczek działają. Zamknięcie dialogu zapisuje zmiany w scenie
  (`obs_frontend_save`), tak samo jak okno Właściwości.
- **Testy:** konstrukcja pustego dialogu i motyw PlayTape w `--studio-layout-only` (100%/125%).
- **NOT TESTED:** rzeczywiste dodanie/usunięcie/zmiana nazwy filtra, kolejność i kontrolki wtyczek
  (zakaz uruchamiania).
- **Następny krok:** własny pasek tytułu okna PlayTape i dalsze usuwanie śladów OBS.

### WIN-06  Własny pasek tytułu okna PlayTape
`P1` · `L` · zależności: WIN-03c
- Host window używał standardowego paska Windows z nazwą PlayTape obok wewnętrznego nagłówka
  PlayTape, więc produkt nadal wyglądał częściowo jak OBS.
- **Zrobione (PR #134):** podklasa okna obsługuje `WM_NCCALCSIZE` i ukrywa natywny caption;
  nagłówek PlayTape jest paskiem tytułu. Dodane przyciski minimalizuj / maksymalizuj /
  przywróć / zamknij (`WindowCaptionButtons`), ikony w stylu PlayTape i tooltipy PL/EN.
  Przeciąganie i dwuklik działają przez natywny `HTCAPTION`, więc Snap, zmiana rozmiaru,
  cień DWM, menu Alt+Spacja i zachowanie paska zadań pozostają systemowe. Maksymalizacja wyrównuje
  klienta do obszaru roboczego monitora. Wysoki kontrast wraca do systemowego paska,
  a tryb Classic nie jest zmieniany. Awaryjnie PLAYTAPE_NATIVE_CAPTION=1 przywraca systemowy
  pasek bez przebudowy.
- **Testy:** `WindowCaptionButtons` w `--studio-layout-only` (widoczność zależna od
  `playtapeCustomFrame`, kliknięcia minimalizuj/maks./przywróć/zamknij, aktualizacja ikony
  po zmianie stanu okna), locale, pełny build.
- **NOT TESTED:** rzeczywisty wygląd, Snap, zmiana rozmiaru z krawędzi, DPI, wiele monitorów,
  wysoki kontrast i Alt+Spacja (zakaz uruchamiania PlayTape). Snap Layouts po najechaniu na
  przycisk maksymalizacji nie są obsłużone - osobny follow-up.

### PERF-02  D3D11VA dla 4K AV1
`P1` · `M` · zależności: PERF-01b
- Software 4K AV1 w odtwarzaczu: seek ~850-1030 ms, pamięć +628 MB, wysokie użycie CPU.
- **Zrobione (PR #135):** na Windows player preferuje dekoder D3D11VA dla AV1 o powierzchni
  co najmniej 2560×1440 (4K/1440p). Ramka sprzętowa jest przenoszona do CPU
  (`av_hwframe_transfer_data`) i skalowana w istniejącym workerze, więc UI i audio bez zmian.
  H.264 i 1080p AV1 pozostają na software, bo tam sprzęt wypada wolniej w benchmarku.
  Automatyczny fallback do software przy braku urządzenia lub dekodera;
  `PLAYTAPE_DISABLE_HWDECODE=1` wyłącza sprzęt, `PLAYTAPE_FORCE_HWDECODE=1` wymusza go
  (diagnostyka). Edytor i okno odtwarzacza pokazują „sprzętowo”, gdy dekoder jest aktywny.
- **Benchmark 2026-11-29 (ten PC):** 4K AV1 seek **640-735 ms** (software 850-1030), pamięć
  **+246-249 MB** (software +628), max UI gap 6-7 ms; load 165-229 ms (software ~190).
  1080p AV1 i H.264 bez zmian (software). Wymuszony sprzęt dla H.264 jest wolniejszy
  (4K H.264 seek 270 ms vs 140-190 ms), dlatego heurystyka jest wąska.
- **Testy:** `--video-benchmark` z asercjami pozycji po seeku (0 failures, hw=1 dla 4K AV1
  na tym PC), `--video-player-only`, `--studio-layout-only` 100%/125%, pełny test i locale PASS.
  `PLAYTAPE_DISABLE_HWDECODE=1` przechodzi ścieżkę software.
- **NOT TESTED:** rzeczywista aplikacja, GPU właściciela, AV1 10-bit/HDR, zmiana GPU/sterownika
  w trakcie sesji i zużycie CPU w grze.

### WIN-07 · Przeciąganie i krawędź głównego okna

Zwracaj natywne trafienie w pasek tytułu dla etykiet i pustej części nagłówka.
Przyciski pozostają klikalne. Zachowaj zmianę rozmiaru przy krawędziach, widoczny
obrys po przywróceniu i maksymalizację w obszarze roboczym monitora.

### WIN-08 · Obsługa kliknięć w nagłówku i wygląd okna

Podgląd Studio zachowuje natywną powierzchnię. Sprawdź, czy rzeczywisty
odbiorca kliknięcia zwraca trafienie w pasek tytułu dla etykiety i pustego
miejsca, a kliknięcie przycisku zapisu trafia do kontrolki. Przyciemnij obrys
okna i uprość pusty stan biblioteki klipów.

## M11 — Premium (później, po M10)

Tylko projekt, bez kodu, dopóki właściciel nie zdecyduje (**DEC-7**). Ograniczenie GPL: żadnych
zamkniętych modułów linkowanych z libobs/PlayTape. Zgodne opcje:
- usługi sieciowe (hosting i linki do klipów, synchronizacja, kopie zapasowe w chmurze) — klient w
  PlayTape (GPL), serwer osobno;
- osobny proces (np. analiza AI highlightów) komunikujący się przez lokalne HTTP/IPC;
- płatne wsparcie / wcześniejszy dostęp do buildów (nadal GPL).
Zasada z `PRODUCT_VISION.md`: lokalne funkcje nigdy za paywallem.

---

## Decyzje właściciela (agent ich nie podejmuje)

| ID | Pytanie | Rekomendacja audytu |
|---|---|---|
| DEC-1 | Domyślny kodek | H.264 (sprzętowy), AV1/HEVC jako opcja |
| DEC-2 | Domyślny skrót zapisu | wybór w kreatorze; domyślnie np. F8 (nie F10; unikać Alt+F9/Alt+F10 zajętych przez NVIDIA) |
| DEC-3 | Wariant slim bez CEF/usług streamingowych | Tak, jako domyślna paczka; pełna jako opcja |
| DEC-4 | CI | Linux CI dla logiki (tanie) + ewentualnie self-hosted runner |
| DEC-5 | Kiedy repo publiczne | Przed pierwszą publiczną binarką (wymóg GPL) |
| DEC-6 | Sprawdzanie aktualizacji (sieć) | Opt-in, tylko powiadomienie |
| DEC-7 | Model Premium | Usługi sieciowe/osobny proces, po M10 |
| DEC-8 | Studio ukryte domyślnie (tryb zaawansowany) | Tak |
| DEC-9 | Smart Clips schowane domyślnie (właściciel ich nie używa) | Podjęta: widoczne, ale wyszarzone jako eksperymentalne |

### Podjęte decyzje

- **DEC-1 (2026-11-27):** domyślny kodek **H.264 sprzętowo**; AV1/HEVC jako opcja w Ustawieniach.
- **DEC-2 (2026-11-27):** domyślny skrót zapisu **F8** (nie F10; unikać Alt+F9/F10 od NVIDIA).
- **DEC-3 (2026-11-27):** slim jako domyślna paczka, ale **źródło „Przeglądarka” (CEF) zostaje**;
  usuwać tylko integracje streamingowe/websocket/VLC/NDI/DeckLink/AJA.
- **DEC-4 (2026-11-27):** Linux CI tylko dla `playtape-logic` + `check-locale.py`; self-hosted
  Windows później, opcjonalnie.
- **DEC-5 (2026-11-27):** repo publiczne przed pierwszą publiczną binarką (GPL).
- **DEC-6 (2026-11-27):** aktualizacje tylko opt-in i tylko powiadomienie, bez auto-instalacji.
- **DEC-7 (2026-11-27):** model Premium — **dużo później**, po M10; bez zmian w kodzie teraz.
- **DEC-8 (2026-11-27):** Studio ukryte domyślnie, włączane w Ustawieniach → Zaawansowane.
- **DEC-9 (2026-12-10):** Smart Clips **zostają widoczne, ale wyszarzone** jako funkcja eksperymentalna. Użytkownik musi
  ją świadomie włączyć w ustawieniach, po ostrzeżeniu, że nie była odpowiednio przetestowana ani zabezpieczona i nie wiadomo,
  jak zareagują na nią gry. Nie chowamy jej.


## Karty dodane 2026-11-28 (przekazanie pracy)

### N-01 · Sygnał nieudanego zapisu powtórki
`P1` · `S` · zależności: —
- `NotificationManager::notify_replay_error(msg)` istnieje (dźwięk błędu, tray z debounce 10 s), ale nikt go nie woła.
  Wołać z `ReplayController` przy odrzuceniu zapisu (bufor nieaktywny, mało miejsca, wyjątek) i przy `on_save_timeout`;
  na wątku głównym (`post_to_main`). Dodać toast nad grą (`toast_requested`) z kluczem EN/PL.
- **Akceptacja:** [ ] test w trybie testowym: odrzucony zapis → `last_notification_type() == "replay_error"` (dodać
  getter, jeśli brak); [ ] brak powiadomienia przy udanym zapisie; [ ] `check-locale --strict` OK.

### N-02 · Sygnał utraty przechwytywania
`P2` · `S` · zależności: —
- `notify_capture_lost(game)` nie jest wołane. Wołać z `CaptureStateManager` przy przejściu Capturing → Failed/brak
  klatek, nie przy normalnym wyjściu z gry; debounce 60 s na grę.
- **Akceptacja:** [ ] test przejść stanów (`inject_state`) w `test_capture_state.cpp`.

### DEV-01 · Doktor kompozycji tylko w buildzie deweloperskim
`P2` · `S` · zależności: —
- `composition_doctor.cpp` czyści syntetyczne źródła z capture suite i ma ścieżkę `build_x64/...` na sztywno. Przenieść
  do bloku `if(PLAYTAPE_DEV_TOOLS)` w `CMakeLists.txt`, skrót i pozycję menu za `#ifdef PLAYTAPE_DEV_TOOLS`.
- **Akceptacja:** [ ] zwykły build i testy GREEN; [ ] build z `-DPLAYTAPE_DEV_TOOLS=ON` się kompiluje.

### SC-07 · Sprzątanie konfiguracji CS2 GSI
`P2` · `S` · zależności: —
- Po wyłączeniu Smart Clips dla CS2 wołać `CS2GameEventProvider::uninstall_gsi_config()`; w `installer/playtape_setup.iss`
  usuwać `gamestate_integration_playtape.cfg` przy deinstalacji (ścieżka z rejestru Steam jak w `find_cs2_cfg_dir`).
- **Akceptacja:** [ ] test z katalogiem tymczasowym (instaluj → odinstaluj → brak pliku).

### UX-15a · Strona Skróty przy 1280 px
`P2` · `S` · zależności: —
- W `--ui-tour` (`1280x720_05_settings-hotkeys.png`) prawa kolumna i przycisk „Przywróć domyślne” są ucięte.
  Wiersze `HotkeyRowWidget`: opis z zawijaniem, przyciski `QSizePolicy::Preferred`, bez stałych szerokości.
- **Akceptacja:** [x] zrzuty 1280 i 1920 bez poziomych przycięć.

### REL-08 · Wydanie 0.19.0 (paczki)
`P1` · `S` · zależności: —
- `scriptsump-version.ps1 -Version 0.19.0 -Suffix m12`, `package-portable.ps1`, `build-installer.ps1`,
  `verify-package.ps1`. Tabela wersji w `STATUS.md`. Nie publikować wydania na GitHubie bez zgody właściciela.
- **Akceptacja:** [ ] `verify-package.ps1` PASS; [ ] wpis w STATUS z wynikiem.

### UX-17 · Ekran Gry i linki projektu
`P1` · `M` · zależności: UX-15a
- Pierwszy widok prowadzi od stanu bufora do zapisu i ostatniego klipu. Spójna typografia, spokojny akcent fioletu i jedna dominująca akcja.
- Element wersji w stopce otwiera menu Erza Studio, repozytorium PlayTape, profilu 9Erza, Buy Me a Coffee oraz dialogu „O programie”.
- **Akceptacja:** [x] zrzuty ekranu Gry w obu rozmiarach i menu w `--ui-tour`; [x] EN/PL; [x] test adresów, dialogu i stanu ręcznego bufora.

### UX-18 · Wspólny styl biblioteki, edytora i ustawień
`P1` · `M` · zależności: UX-17, A-01e
- Przenieść typografię i hierarchię akcji z ekranu Gry do pozostałych głównych widoków. Ograniczyć obramowania wewnątrz kart.
- Biblioteka: zdjęcie klipu, czytelna nazwa i zwięzłe metadane. Edytor: oś czasu i akcja eksportu widoczne w pierwszym planie. Ustawienia: powtarzalne nagłówki, sekcje i stany fokusu.
- **Akceptacja:** [x] przegląd w `--ui-tour` przy 1280×720 i 1920×1080; [x] podstawowe działania widoczne w obu językach i dostępne z klawiatury.

### BRAND-01 · Oficjalna ikona i README
`P1` · `S` · zależności: UX-18
- Oficjalny wielorozmiarowy ICO w aplikacji, zasobniku i instalatorze. Kolorowy znak w nagłówku PlayTape.
- README na GitHub z wersją znaku na jasne i ciemne tło, zrzutem z klipem pokazowym, instrukcją budowania
  i odnośnikami do Erza Studio, profilu 9Erza oraz Buy Me a Coffee.
- **Akceptacja:** [x] `agent-check -Tour` GREEN; [x] aplikacja zawiera sześć oryginalnych rozmiarów ICO;
  [x] instalator zawiera tę samą ikonę; [x] zrzut z oficjalnym logo i render README na GitHubie.

### WEB-01 · Karta PlayTape na erza.studio
`P2` · `M` · zależności: UX-17
- W repozytorium [Erza Studio](https://github.com/9Erza/erza-studio-pages) przygotować kartę w sekcji narzędzi Windows oraz ścieżkę `/playtape/`. Użyć wspólnego arkusza i skryptu oraz przełącznika EN/PL.
- Opisać zapis powtórek, bibliotekę i przycinanie klipów jednym krótkim przebiegiem. Użyć zrzutów z neutralnym materiałem demonstracyjnym. Dodać Buy Me a Coffee oraz powrót do katalogu Erza Studio.
- Repo jest publiczne (2026-12-11): link do repo można dodać; link pobierania dopiero po publikacji wydania.
- **Akceptacja:** [x] lokalna gałąź `codex/playtape-project-page` (commit `f021fa2`); [x] podgląd desktop/mobile
  w EN/PL, działające odnośniki i powiększanie zrzutów.

### ST-01 · Szybkie dodawanie tekstu i zmiana nazwy źródła
`P2` · `S` · zależności: A-01d3
- Kafelek „Tekst” przekazuje `text_gdiplus_v2`, ale szybkie dodawanie obsługuje tylko gałąź `text_gdiplus`.
- Zmiana nazwy źródła porównuje wskaźniki znaków zamiast treści, więc zatwierdzenie tej samej nazwy nadal zapisuje scenę.
- **Akceptacja:** [ ] szybka akcja dodaje tekst; [ ] ta sama nazwa pomija zapis sceny.

### ST-02 · Układ Studio przy 1280×720
`P2` · `S` · zależności: A-01d3
- Zrzut Studio pokazuje ucięte etykiety części akcji przekształceń i kanałów miksera.
- **Akceptacja:** [ ] pełne nazwy lub krótsze etykiety z podpowiedziami w EN/PL przy obu rozdzielczościach touru.

### STUDIO-01 · Studio zawsze dostępne: sceny, kamera i nakładki
`P0` · `M` · zależności: UX-22c
- Studio było ukryte za `studio_advanced_visible=false`, więc zniknęły sceny, kamera i
  nakładki. Studio ma być stałym elementem nawigacji, a przełącznik w Ustawieniach ma
  dotyczyć tylko skrótu do klasycznego OBS.
- Dodać wybór sceny, tworzenie nowej sceny, zmianę nazwy i usunięcie (PPM na liście scen).
- Dodać nakładkę URL (`browser_source`) do szybkich kafelków i menu „Dodaj źródło”.
- **Akceptacja:** [ ] Studio widoczne bez trybu zaawansowanego; [ ] scena przełącza się i
  tworzy; [ ] kamera i nakładka dodają się do sceny; [ ] zrzuty 1280/1920.

## Przebudowa produktu

Karty WIN-01, QA-01 i UX-19–UX-27 z kryteriami odbioru zawiera [plan przebudowy PlayTape](PREMIUM_REDESIGN.md).

## Karty z audytu 2026-12-10

Źródło: [`AUDIT_2026-12-10.md`](AUDIT_2026-12-10.md). Kolejność: [`archive/ROADMAP_2026-12.md`](archive/ROADMAP_2026-12.md) (plan zamknięty 2026-12-10).
Zasada nadrzędna: właściciel może grać na tym samym PC. Nie uruchamiaj aplikacji z oknem, nie rób `-Tour`
i nie zabijaj procesów PlayTape spoza `build_x64`, dopóki właściciel wprost na to nie pozwoli.

### GIT-01 · Scalić wydanie 0.20.0-alpha.1 do `main`
`P0` · `S` · zależności: — · tylko Windows
- Zweryfikować gałąź #151 (`agent/rel-17-initial-release`) przez `agent-check.ps1` (bez `-Tour`, jeśli właściciel gra).
- Scalić #151 do `main` (zawiera #142–#150), zamknąć #142–#150 z komentarzem „zastąpione przez #151”.
- Nie tworzyć tagu ani GitHub Release (REL-01/REL-02 i publikacja to decyzje właściciela).
- Rozwiązać konflikty z PR audytu 2026-12-10 (ROADMAP/STATUS/BACKLOG: zachować obie sekcje).
- **Akceptacja:** [ ] `main` zawiera REL-09…REL-17; [ ] brak otwartych szkiców alpha; [ ] `agent-check` GREEN.

### DEV-03 · `agent-check.ps1` bezpieczny przy grającym właścicielu
`P0` · `S` · zależności: —
- Zatrzymywać tylko procesy `PlayTape.exe` uruchomione z `build_x64\rundir` (nie zainstalowaną/portable wersję właściciela).
- Build i testy z priorytetem `BelowNormal` (procesy potomne dziedziczą klasę), `-Jobs` (domyślnie połowa rdzeni).
- `-Tour` wymaga dodatkowo `-AllowWindows`; bez niego wypisać `TOUR: SKIPPED`.
- **Akceptacja:** [ ] uruchomiona zainstalowana PlayTape przeżywa `agent-check`; [ ] build działa z `-Jobs 4`;
  [ ] `-Tour` bez `-AllowWindows` niczego nie otwiera; [ ] AGENTS.md opisuje nowe przełączniki.

### DEV-04 · Tour bez okien na pulpicie
`P1` · `M` · zależności: DEV-03
- Sprawdzić `--ui-tour` z `QT_QPA_PLATFORM=offscreen` (Qt 6 renderuje widgety do bufora; `grab()` działa).
  Podgląd OBS (D3D) i test geometrii okna natywnego będą niedostępne: oznaczyć je w raporcie jako `SKIPPED`.
- `agent-check.ps1 -TourOffscreen`: zrzuty stron i dialogów bez fokusu i bez okien; pełny `-Tour` tylko z `-AllowWindows`.
- **Akceptacja:** [x] tour offscreen kończy się kodem 0 i daje PNG stron; [x] na pulpicie nic się nie pojawia;
  [x] AGENTS.md: domyślnie `-TourOffscreen`.
- ✅ 2026-12-10. Wtyczki `offscreen` nie ma w obs-deps, więc użyta jest `minimal:enable_fonts`.

### DEV-05 · Martwe zrzuty okien OBS w tourze
`P3` · `S` · zależności: DEV-04 · tylko Windows
- `capture_source_dialogs` (`ui_tour.cpp`) szuka `OBSBasicProperties`/`OBSBasicFilters` wśród dzieci okna PlayTape,
  a ich rodzicem jest ukryte okno OBS; `ApplyPlayTapeSourceDialogStyle` też może nie znaleźć workspace. Log:
  „could not open the off-screen dialog”. Sprawdzić, czy w pełnym `-Tour` te okna nie pojawiają się na pulpicie.
- Produkt używa `SourcePropertiesDialog`/`SourceFiltersDialog` (już zrzucane): usunąć martwe zrzuty albo je naprawić.
- **Akceptacja:** [x] log touru bez ostrzeżeń o oknach źródeł; [x] żadne okno OBS nie zostaje otwarte.
- **Zrobione:** z `capture_source_dialogs` usunięte `obs_frontend_open_source_properties/filters` i szukanie
  `OBSBasicProperties`/`OBSBasicFilters`; zostały zrzuty `SourcePropertiesDialog`/`SourceFiltersDialog` na jednym źródle.
  Martwa flaga `playTapeGrabbingSourceDialogs` usunięta z `style_source_dialog`. Pełny tour ma teraz 50 PNG.

### DEV-06 · `agent-check.ps1` bez `cmake` w PATH nie może być zielony
`P0` · `S` · zależności: DEV-03 · tylko Windows
- W zwykłym PowerShellu (nie „Developer Prompt”) `cmake`/`ctest` nie są w PATH. Skrypt nic nie budował, uruchamiał
  stare `test-playtape-core.exe` i stare `test-playtape-logic.exe` i pisał `TESTS: OK` / `LOGIC: OK`.
- Tak ukrył błąd kompilacji MSVC w `logic/tests/test_parsers.cpp` z T-09 (surowy literał w argumencie makra `PT_CHECK`).
- **Akceptacja:** [x] `cmake` z Visual Studio (vswhere) lub `Program Files`, brak → RED; [x] błąd budowania testów
  lub logiki → FAIL; [x] `test_parsers.cpp` kompiluje się na MSVC.

### DEV-07 · Surowe literały w `PT_CHECK` w testach logiki na MSVC
`P2` · `S` · zależności: DEV-06 · tylko Windows
- `logic/tests/test_logic.cpp:472-478` (`battle_net_product_id(R"("C:\...)")`): MSVC daje C4129 „nierozpoznana sekwencja ucieczki”,
  czyli preprocesor czyta surowy literał w argumencie makra jak zwykły. Test przechodzi, ale może sprawdzać inny tekst niż na GCC.
- Wyciągnąć literały przed `PT_CHECK` (jak w DEV-06) i dodać `/we4129` dla testów logiki, żeby to wracało jako błąd.
- **Akceptacja:** [x] build logiki na MSVC bez C4129; [x] te same asercje przechodzą na MSVC i w CI.
- **Zrobione inaczej niż w karcie:** warunek był liczony poprawnie, psuł się tylko tekst `#cond` w komunikacie `PT_CHECK`
  (stary preprocesor MSVC). Osobny build logiki dostał `/Zc:preprocessor /we4129` (pełny build OBS ma `/Zc:preprocessor`
  od zawsze), więc literałów nie trzeba było przepisywać.

### L-12 · Pozostałe ścieżki UTF-8 bez `to_path`
`P1` · `S` · zależności: L-05b
- `replay_controller.cpp` (`fs::exists`/`fs::file_size` na `last_saved_clip_.path`), `game_catalog.cpp`
  (biblioteki Steam z VDF, `InstallLocation` Epic), `encoder_manager.cpp` (`write_profile_ini`).
- Test: katalog tymczasowy z `ąćęłńóśźż` — biblioteka Steam z VDF i manifest Epic wskazujące na ten katalog.
- **Akceptacja:** [ ] brak `fs::path(<std::string>)` w `core/`, `frontend/`, `platform/` (grep w PR); [ ] test PASS na Windows.

### PERF-03 · Zapis klipu bez blokowania wątku UI
`P1` · `M` · zależności: GIT-01
- `register_new_replay`/`register_smart_clip`/`register_exported_clip`: zarejestrować klip od razu z
  `basic_file_info`, a `ffprobe` uruchomić asynchronicznie (jak skan z L-01) i uzupełnić metadane po `finished`.
- `SmartClipScheduler`: jeden `ffprobe` zamiast dwóch; offset znacznika liczyć po uzupełnieniu czasu trwania.
- `enforce_size_limit` (Kosz) poza wątkiem UI albo odroczony do końca sesji gry.
- Pomiar: test z fałszywym `ffprobe` (opóźnienie 2 s) — czas wywołania rejestracji < 50 ms.
- **Akceptacja:** [ ] test czasu PASS; [ ] metadane (czas, rozdzielczość) uzupełniają się w bibliotece; [ ] Smart Clip ma znacznik.

### PERF-04 · Brak wybudzeń przy zminimalizowanym oknie
`P2` · `S` · zależności: —
- Ten sam tryb oszczędny co w zasobniku (`on_window_hidden_to_tray`) przy `WindowMinimized`: timer statusu,
  mierniki i podgląd OBS wyłączone, przywrócone po `WindowNoState`.
- **Akceptacja:** [x] test widgetu: minimalizacja zatrzymuje timer; [ ] `measure-idle.ps1` przy zminimalizowanym oknie (pomiar właściciela, opcjonalny).
- **Zrobione:** `frontend/minimize_power_save.*` (filtr `WindowStateChange`, bez odpytywania), podpięte w
  `frontend/workspace_power_save.cpp` (tam też logika zasobnika). Podgląd wraca po przywróceniu, jeśli był włączony.

### T-08 · CI: ostrzeżenia jako błędy i sanitizery dla logiki
`P1` · `S` · zależności: — · ✅ PR audytu 2026-12-10
- Drugi job w `playtape-logic.yml`: `-Wall -Wextra -Werror`, ASan + UBSan.
- **Akceptacja:** [x] job zielony; [x] naprawione ostrzeżenie `%lld` w `game_session.hpp`.

### T-09 · Parsery danych z zewnątrz w `playtape-logic`
`P1` · `M` · zależności: T-08
- Przenieść czyste części: parser żądania HTTP GSI (nagłówki, `Content-Length`, limit), wyciąganie pól z JSON
  `ffprobe`, porównanie wersji/tagów z GitHub Releases (jeśli jeszcze nie w logice). Qt zostaje w `core/`.
- Testy brzegowe (ucięte nagłówki, ogromny `Content-Length`, brak ciała) i krótki fuzz (libFuzzer, tylko lokalnie/CI).
- **Akceptacja:** [x] testy w `logic/tests`; [x] `core/` używa funkcji z logiki; [x] CI zielone z sanitizerami.
- **Zrobione:** `logic/{json_value,http_request,cs2_gsi,ffprobe_output,release_info}`, testy w
  `logic/tests/test_parsers.cpp`. Cel libFuzzer (`PLAYTAPE_LOGIC_FUZZ`) **nie był uruchomiony**.

### A-02b · Potok „po zapisie klipu” poza workspace
`P2` · `M` · zależności: PERF-03
- Wydzielić z `PlayTapeWorkspace` (zmiana nazwy L-02, ikona gry, rejestracja, limit biblioteki, sprawdzenie dysku)
  do `core/clip_save_pipeline.{hpp,cpp}` bez widgetów; workspace tylko wyświetla wynik (toast, notatka).
- **Akceptacja:** [x] workspace < 3 000 linii; [x] test potoku w trybie testowym; [x] identyczne komunikaty.
- **Zrobione:** `core/clip_save_pipeline.*` (ikona gry i krótki klip przez hooki z frontendu), test
  `tests/test_clip_save_pipeline.cpp`. Żeby zejść poniżej 3 000 linii, także skróty OBS → `frontend/workspace_hotkeys.*`,
  kreator → `frontend/workspace_first_run.cpp` i usunięte nieużywane pomocnicze funkcje. Zapis w grze: **NOT TESTED**.

### DOC-01 · Lżejsze dokumenty dla agentów
`P2` · `S` · zależności: GIT-01
- Dziennik `STATUS.md` starszy niż bieżący miesiąc → `archive/STATUS_2026-11.md`; w `STATUS.md` zostaje stan i ostatnie wpisy.
- `ROADMAP.md`: usunąć zrobioną listę „Next up”, poprawić numerację „Po przebudowie”; zakończone etapy zwinąć do odnośnika.
- `ARCHITECTURE.md`: aktualna mapa katalogów `plugins/playtape-core` (audyt A-5).
- **Akceptacja:** [x] `STATUS.md` < 250 linii; [x] `ROADMAP.md` bez zrobionej listy; [x] linki działają.
- **Zrobione:** archiwa `archive/STATUS_2026-11.md` i `archive/ROADMAP_2026-11.md`, nowa mapa w `ARCHITECTURE.md`,
  zasady krótkich dokumentów w `AGENTS.md` → „Keeping the docs short”.

### SC-08 · Smart Clips dla Dota 2 (propozycja funkcji)
`P3` · `M` · zależności: T-09
- Dota 2 ma Game State Integration w tym samym formacie co CS2. Użyć wspólnego serwera GSI i parsera z T-09,
  osobny plik `gamestate_integration_playtape.cfg` w `game/dota/cfg/gamestate_integration/`.
- Zdarzenia: zabójstwo, multi-kill, śmierć (opcjonalnie). Reguły w `highlight_rules`.
- **Akceptacja:** [x] testy parsera na nagranych JSON; [x] instalacja/usunięcie cfg jak SC-07; test w grze 👤 NOT TESTED.
- **Zrobione:** `logic/dota2_gsi` (parser + `Dota2EventTracker`: baza przy pierwszym payloadzie meczu, multi-kill w oknie 18 s,
  śmierć), `core/dota2_gsi_provider` (token, appid 570, cfg w `game/dota/cfg/gamestate_integration/`), serwer CS2 przekazuje
  appid 570, reguły `dota2_multikill` (wł.), `dota2_single_kill` i `dota2_death` (wył.), przełącznik i przycisk cfg w ustawieniach.
  JSON-y w testach są złożone ręcznie wg dokumentacji GSI, nie nagrane z gry. Dota 2 wymaga opcji `-gamestateintegration`.

### R-08 · Ostrzeżenie o miejscu na dysku przed startem bufora (propozycja funkcji)
`P3` · `S` · zależności: —
- Dziś `check_disk_space` działa dopiero po zapisie klipu. Sprawdzić wolne miejsce przy starcie sesji gry
  (szacunek: bitrate × długość bufora × 3) i ostrzec toastem przed pierwszym zapisem.
- **Akceptacja:** [x] funkcja szacunku w `playtape-logic` z testem; [x] jeden toast na sesję.
- **Zrobione:** `logic/disk_space.hpp`, `NotificationManager::check_session_disk_space`. Toast w grze: **NOT TESTED**.

### L-13 · Ostrzeżenie o dysku po zapisie klipu przy polskich znakach
`P2` · `S` · zależności: — · tylko Windows
- `NotificationManager::check_disk_space` zamienia ścieżkę UTF-8 na `wstring` bajt po bajcie, więc dla folderu
  z polskimi znakami sprawdzenie nie działa. Użyć `to_path`.
- `notify_low_disk` nie ustawia `m_last_saved_clip_path`, więc klik w powiadomienie nie otwiera folderu nagrań.
- **Akceptacja:** [x] test z folderem `ąćęłńóśźż`; [x] klik otwiera folder nagrań.
- **Zrobione:** `NotificationManager::free_disk_bytes` (przez `to_path`), `notify_low_disk` zapisuje folder jako cel kliknięcia.
  Test w `test_background_runtime.cpp`. Dymek w zasobniku na żywo: **NOT TESTED**.

### BUILD-01 · Build na MSVC 19.52 bez ręcznej flagi
`P1` · `S` · zależności: — · tylko Windows
- Świeży `cmake --preset windows-x64` z VS 2026 18.13 (MSVC 19.52) kończy się błędem C2220: ostrzeżenie C4244
  w niezmienionym `libobs/obs-properties.c:1252`. Obejście: `-DCMAKE_COMPILE_WARNING_AS_ERROR=OFF`.
- Naprawić bez edycji `libobs`: np. wyłączyć tylko C4244 dla celu `libobs` albo poczekać na poprawkę upstream.
- **Akceptacja:** [x] świeży build z samego presetu przechodzi; [x] kod PlayTape nadal buduje się bez nowych ostrzeżeń.
- **Zrobione:** `/wd4244` tylko dla `libobs/obs-properties.c`, ustawiane w głównym `CMakeLists.txt`.
  Usunąć po poprawce w upstream OBS.

## Plan UI 2026-12

Kolejność: [`ROADMAP.md`](ROADMAP.md) → „Plan UI 2026-12”. Przegląd zrzutów `--ui-tour` z 2026-12-10 (1280×720, 1920×1080).

**Zasady projektu (obowiązują każdą kartę UI):**
- Kolory, rozmiary pisma, odstępy i promienie tylko z tokenów `archive/M4F_DESIGN_SPEC.md` (tło `#0D1017`, karty `#171C27`,
  akcent `#8178FF`; pismo 26/18/15/13/12 px; odstępy 4–32 px). Dziś w `frontend/` jest **260** wywołań `setStyleSheet`
  i **154** różne kolory hex, a 57 miejsc ma pismo 10 px: każdy PR UI zmniejsza te liczby, nigdy nie zwiększa.
- Polskie nagłówki zdaniem („Ustawienia nagrywania”), nie Title Case. Krótko: jedno zdanie opisu pod nagłówkiem, nie trzy.
- Jedna główna (fioletowa) akcja na ekran. Reszta przyciski drugorzędne lub tekstowe.
- Puste stany mówią, co zrobić, i mają jeden przycisk. Żadnych pustych prostokątów bez treści.
- 1920×1080 to też układ docelowy: treść ma wypełniać ekran sensownie, nie wisieć w górnej połowie.
- Wydajność wygrywa z efektem: żadnych animacji ani timerów, gdy okno jest ukryte lub zminimalizowane (PERF-04).
- Każda karta UI: przed i po w `scratch\ui-tour` (oba rozmiary), opis zmian w PR, nowe teksty EN+PL.

### UI-02 · Tour z przykładowymi danymi i galerią
`P0` · `M` · zależności: — · tylko Windows
- Dziś tour pokazuje tylko puste stany: biblioteka „Nie masz jeszcze nagrań”, edytor „Wybierz klip”, strona główna
  „Czeka na grę”. Najważniejszych ekranów nie da się ocenić bez okien.
- Fixture dla `--ui-tour` (`PT_DEV_ONLY`): tymczasowy folder z 8–12 krótkimi klipami generowanymi przez ffmpeg
  (`testsrc2`, różne długości, 2–3 „gry”, jeden ulubiony, jeden Smart Clip), indeks klipów tylko w portable/temp.
  Nigdy nie dotyka `%USERPROFILE%\Videos\PlayTape`.
- Dodatkowe kroki touru: biblioteka z klipami, zaznaczanie, edytor z klipem, strona główna w stanie „bufor działa” i „gra wykryta”
  (stan wstrzyknięty w test mode, bez prawdziwej gry), toast po zapisie.
- `scratch\ui-tour\index.html`: galeria wszystkich PNG (oba rozmiary obok siebie), do przeglądu jednym kliknięciem.
- **Akceptacja:** [x] nowe zrzuty z danymi; [x] folder fixture usuwany po tourze; [x] `-TourOffscreen` GREEN (2026-12-10, 55 PNG).

### UX-28 · Ustawienia pokazują inny enkoder niż używany
`P1` · `S` · zależności: — · tylko Windows
- Strona główna: `recording_encoder_label()` (enkoder z profilu OBS, w tourze „Software (x264)”). Ustawienia → Nagrywanie:
  plakietka „Enkoder: AMD AMF H.264” z `find_best_for_codec` (najlepszy **dostępny**), `recording_page.cpp:~792`.
- Użytkownik widzi dwa różne enkodery. Plakietka ma pokazywać używany enkoder; gdy lepszy sprzętowy jest dostępny,
  osobna podpowiedź „Dostępny AMD AMF H.264 — użyj” (zmiana tylko po kliknięciu, AGENTS: nie nadpisywać ustawień).
- **Akceptacja:** [x] obie strony pokazują ten sam enkoder; [x] test na etykiecie; [x] zrzut ustawień (2026-12-11).

### UX-29 · Ucięte przyciski na stronie głównej (bufor działa, 1280×720)
`P1` · `S` · zależności: — · tylko Windows
- „Zapisz klip teraz (F8)”, „Zatrzymaj bufor powtórek” i „Studio” w jednym rzędzie nie mieściły się w karcie
  (`1280x720_02_games-buffering.png`). Wydzielone z UI-05; reszta UI-05 bez zmian.
- Rozwiązanie: „Studio” w osobnym rzędzie. Szerokość minimalna okna (960×540) nie jest objęta zrzutami touru.
- **Akceptacja:** [x] pełne napisy na zrzucie 1280×720; [x] test układu rzędów (2026-12-11).

### UI-03a · Tokeny projektu i zapadka na style inline
`P0` · `M` · zależności: UI-02 · tylko Windows
- Tokeny z M4F jako klasy w `theme/playtape.qss` (np. `[class~="ptTextMuted"]`, `ptCaption`, `ptCard`, `ptChip`, `ptPrimary`)
  i mała funkcja `set_pt_class(widget, "…")`. Kolory statusu (sukces/ostrzeżenie/błąd) też jako klasy.
- `scripts/check-ui-styles.py`: liczy `setStyleSheet(` z literałem, kolory hex i `font-size` < 12 px w `frontend/`; drukuje liczby
  i porównuje z progiem w pliku (zapadka w dół), `agent-check.ps1` raportuje jak UI LITERALS.
- W tej karcie przenieść style ze wspólnych miejsc (nagłówek, pasek boczny, karty, chipy statusu). Ekrany robią UI-05…UI-09.
- **Akceptacja:** [x] skrypt + próg w repo; [x] liczba `setStyleSheet` niższa niż 260 (197); [x] zrzuty bez regresji (mikser).
- Zrobione: mikser audio (43 style inline), `pt_style.hpp`, tokeny w `playtape.qss`, `check-ui-styles.py` + `ui-styles-limits.json`.
  Nagłówek, pasek boczny, karty i chipy ekranów zostają do UI-05…UI-09 (tam obniżać próg: `check-ui-styles.py --update`).

### UI-04 · Smart Clips jako funkcja eksperymentalna (DEC-9)
`P1` · `S` · zależności: — (DEC-9 podjęta) · tylko Windows
- Smart Clips są dziś w filtrze biblioteki, na stronie głównej („Smart Clips: Wyłączone”) i na stronie ustawień.
  Zostają **widoczne, ale wyszarzone**, z plakietką „Eksperymentalne” (EN „Experimental”).
- Strona Smart Clips: na górze ramka ostrzeżenia (kolor ostrzeżenia z tokenów): funkcja nie była odpowiednio przetestowana
  ani zabezpieczona; nie wiadomo, jak zareagują na nią gry (także systemy anti-cheat); używasz na własne ryzyko.
  Pod spodem przełącznik „Włącz funkcje eksperymentalne Smart Clips”. Dopiero po nim aktywne są: główny przełącznik,
  gry, suwaki i przyciski cfg. Przy włączaniu okno potwierdzenia z tym samym ostrzeżeniem (domyślny przycisk: „Anuluj”).
- Nowy klucz `Config::smart_clips_experimental_ack` (domyślnie false). Bez niego: `smart_clips_enabled` jest traktowane jako
  false, żaden serwer GSI ani LoL API nie startuje, wpisy cfg nie są proponowane. Istniejący użytkownik z włączonymi
  Smart Clips też musi potwierdzić (migracja: ack=false, funkcja wyłączona, komunikat jednorazowy).
- Filtr „Smart Clips” w bibliotece i linia na stronie głównej: wyszarzone z plakietką i podpowiedzią
  „Funkcja eksperymentalna — włącz w Ustawienia → Smart Clips”.
- **Akceptacja:** [x] domyślnie wszystko wyszarzone, nic nie nasłuchuje; [x] potwierdzenie odblokowuje stronę;
  [x] test konfiguracji i migracji; [x] teksty EN+PL; [x] zrzuty strony Smart Clips przed i po potwierdzeniu (2026-12-11).
- Plakietka w filtrze biblioteki jest skrócona („eksp.”), bo pełne słowo poszerzało pasek filtrów. „Usuń cfg” działa bez zgody (sprzątanie).

### UI-05 · Strona główna (Przechwytywanie)
`P1` · `M` · zależności: UI-03a · tylko Windows
- Status jako bohater ekranu: duże „Nagrywam ostatnie 60 s” z pulsującą kropką, gdy bufor działa; nazwa i ikona gry, gdy wykryta.
- Oś „Długość powtórki” pokazuje, ile bufora jest już zapełnione (wypełnia się od startu do 60 s), zamiast samej podziałki.
- „Ostatni klip”: miniatura, długość, gra, przyciski „Odtwórz” i „Przytnij”; pusty stan z klawiszem F8 narysowanym jak klawisz.
- Dolna karta: zamiast zdań chipy „AMD AMF • 1080p60 • 60 s • 120 GB wolne”; klik prowadzi do ustawień.
- Plakietka stanu w nagłówku powtarza stan z ekranu: chować ją na tej stronie.
- 1920×1080: siatka wypełnia wysokość (dziś dolna połowa ekranu jest pusta).
- Widoczne od UI-02: na 1280×720 w stanie „bufor działa” przyciski są ucięte („Zatrzymaj bufor powtór…”, „(F8”) — `1280x720_02_games-buffering.png`.
- **Akceptacja:** [ ] zrzuty: czeka na grę / bufor działa / gra wykryta / z klipem i bez; [ ] brak timera, gdy okno ukryte.

### UI-06 · Biblioteka klipów
`P1` · `L` · zależności: UI-02, UI-03a · tylko Windows (podziel: UI-06a karty i siatka, UI-06b filtry i zaznaczanie)
- Karty: duża miniatura 16:9, długość w rogu, gra i „2 godz. temu” pod spodem; gwiazdka i menu „…” przy najechaniu.
- Grupy „Dziś”, „Wczoraj”, „Ten tydzień”, potem miesiące.
- Filtry: pole szukania + chipy (Wszystkie / Ulubione / gra), reszta (daty, sortowanie) w jednym menu „Filtry”.
  „Wyczyść filtry” tylko, gdy jakiś filtr działa.
- Zaznaczanie: pasek akcji (Ulubione, Kopiuj, Do Kosza) pojawia się na dole dopiero po zaznaczeniu ≥1 klipu;
  „Zaznacz” to przycisk drugorzędny. Dziś pasek z wyszarzonymi przyciskami jest zawsze widoczny.
- Nagłówek: „Biblioteka” + „12 klipów • 1,4 GB”; „Odśwież” niepotrzebne, jeśli biblioteka sama się odświeża (sprawdzić).
- **Akceptacja:** [ ] zrzuty z danymi UI-02 w obu rozmiarach; [ ] 500 klipów przewija się płynnie (test syntetyczny jak M3C).

### UI-07 · Odtwarzacz i edytor klipu
`P1` · `L` · zależności: UI-06 · tylko Windows (podziel: UI-07a odtwarzanie i skróty, UI-07b eksport)
- Klik w klip otwiera od razu odtwarzacz z osią przycinania (bez osobnego kroku).
- Skróty: Spacja, J/K/L, ←/→ (klatka/5 s), I/O (początek/koniec), Ctrl+E eksport; ściąga skrótów pod „?”.
- Oś: pasek miniatur z klipu (ffmpeg w tle, cache jak `clip_preview_cache`), uchwyty przycinania z czasem.
- Eksport: presety „Oryginał”, „Discord (≤10 MB)”, „720p, mniejszy plik”; po eksporcie „Pokaż w folderze” i „Kopiuj plik”.
- Pusty stan („Wybierz klip z biblioteki”) zastąpić listą 6 ostatnich klipów.
- **Akceptacja:** [ ] zrzuty z klipem; [ ] testy skrótów i presetów (logika presetów w `logic/`).

### UI-08 · Ustawienia
`P2` · `M` · zależności: UI-03a · tylko Windows
- Nagłówki zdaniem i krócej: „Nagrywanie” zamiast „Ustawienia Nagrywania i Akceleracji GPU”, „Folder klipów”
  zamiast „Katalog Zapisu Nagrań i Klipów”.
- Na każdej stronie najpierw 3–4 najważniejsze opcje, reszta w zwijanej sekcji „Zaawansowane”.
- Pasek „Cofnij / Zastosuj” pojawia się tylko przy niezapisanych zmianach, z tekstem „Masz niezapisane zmiany”.
- Wspólny wygląd wierszy: etykieta + krótki opis po lewej, kontrolka po prawej, równe wysokości.
- **Akceptacja:** [ ] zrzuty wszystkich stron; [ ] testy zapisu ustawień bez zmian.

### UI-09 · Studio
`P2` · `M` · zależności: UI-03a · tylko Windows
- Podgląd wyłączony pokazuje dziś dwa placeholdery naraz („Podgląd sceny wstrzymany” i „Podgląd sceny…”): zostawić jeden.
- Mikser: wysokość dopasowana do kanałów (dziś połowa karty jest pusta); kanał „Wył.” szary, nie wyglądający jak przycisk.
- Pasek profilu: profil, scena i „Nowy/Zapisz/Przypnij” w jednym menu profilu; zostaje przełącznik podglądu.
- Panel źródeł: przyciski „+ Gra / Okno / Ekran…” jako siatka z ikonami.
- **Akceptacja:** [ ] zrzuty Studio (3 stany z touru); [ ] testy Studio bez zmian.

### UI-10 · Jeden zestaw ikon
`P2` · `M` · zależności: UI-03a · tylko Windows
- Dziś mieszanka glifów Unicode i emoji (✂, ⋮, ★, ⚡, ⚙) o różnej grubości i rozmiarze. Jeden zestaw SVG
  (np. Lucide, licencja ISC, zgodna z GPL; wpis w `LICENSING.md`), w `theme/icons/`, kolorowany z motywu przez `icon_helper`.
- **Akceptacja:** [ ] żadnych glifów-ikon w przyciskach i pasku bocznym; [ ] licencja opisana; [ ] zrzuty.

### UI-11 · Ruch i reakcje
`P2` · `M` · zależności: UI-05 · tylko Windows
- Przejście stron (przenikanie 120 ms), hover i wciśnięcie przycisków, płynne wypełnianie osi bufora, licznik
  „+1 klip” w pasku bocznym po zapisie.
- Szanuje ustawienie Windows „Efekty animacji” (`SPI_GETCLIENTAREAANIMATION`); żadnej animacji, gdy okno ukryte.
- **Akceptacja:** [ ] test, że animacje są wyłączone przy ukrytym oknie; [ ] `measure-idle.ps1` bez wzrostu (właściciel lub agent bez okien).

### UI-12 · Kreator pierwszego uruchomienia
`P3` · `S` · zależności: UI-10 · tylko Windows
- Dziś krok to tekst i pole skrótu na dużym pustym tle. Dodać ilustrację kroku (klawisz, folder, jakość), kropki postępu,
  w ostatnim kroku „Naciśnij teraz F8, aby sprawdzić skrót” z potwierdzeniem.
- **Akceptacja:** [ ] zrzuty wszystkich kroków; [ ] testy kreatora bez zmian.

### UI-13 · Skala i dostępność
`P2` · `M` · zależności: UI-03a · tylko Windows
- Tour w 125% i 150% DPI (`QT_SCALE_FACTOR` w procesie touru); poprawić ucięte teksty.
- Minimalne pismo 12 px (dziś 57 miejsc ma 10 px), kontrast tekstu ≥ 4,5:1 (sprawdzenie w `check-ui-styles.py` dla par tokenów).
- Widoczny pierścień fokusu i sensowna kolejność Tab na każdej stronie.
- **Akceptacja:** [ ] zrzuty w 3 skalach bez uciętych tekstów; [ ] zero pisma < 12 px.

### UI-14 · Powiadomienie po zapisie klipu
`P3` · `S` · zależności: UI-10 · tylko Windows
- Toast PlayTape (`overlay_toast`): miniatura, „Zapisano 60 s • Counter-Strike 2”, przyciski „Otwórz” i „Przytnij”;
  ten sam styl dla błędów zapisu. Nie kradnie fokusu grze.
- **Akceptacja:** [ ] zrzut toastu z touru; [ ] test, że toast nie aktywuje okna. W grze: **NOT TESTED** do testu właściciela.

### UI-15 · Tło Mica na Windows 11
`P3` · `S` · zależności: UI-03a · tylko Windows
- `DwmSetWindowAttribute(DWMWA_SYSTEMBACKDROP_TYPE)` dla okna głównego i dialogów, pasek boczny półprzezroczysty.
  Wyłączone, gdy przezroczystość w Windows jest wyłączona albo w trybie oszczędzania baterii. Tour offscreen nie pokaże efektu:
  PR z **UI NOT VERIFIED** do obejrzenia przez właściciela.
- **Akceptacja:** [ ] fallback na jednolite tło; [ ] brak wpływu na idle CPU.

## Karty z audytu Code Health 2026-12-11

Źródło: [`AUDIT_2026-12-11_CODEHEALTH.md`](AUDIT_2026-12-11_CODEHEALTH.md).

### QA-06 · Eksport diagnostyki a `PSModulePath`
`P2` · `S` · tylko Windows
- `core/diagnostic_bundle_service.cpp` uruchamia `powershell` (5.1), który dziedziczy środowisko aplikacji.
- Odtworzyć błąd (start z `pwsh`/bash), potwierdzić przyczynę, usunąć `PSModulePath` ze środowiska procesu potomnego
  albo pakować bez PowerShella.
- **Akceptacja:** [x] `test-playtape-core` przechodzi także uruchomiony z `pwsh` zagnieżdżonego w bash.

### QA-07 · Rozbicie ścieżek nagrywania
`P3` · `M` · wymaga testu w grze
- `CaptureStateManager::tick` (zagnieżdżenie 7), `ReplayController::handle_frontend_event` (cc 41).
- Najpierw wydzielić decyzje do `logic/` z testami, potem skrócić funkcje.
- **Akceptacja:** [ ] testy decyzji; [ ] Code Health obu plików rośnie; [ ] ręczny test przechwytywania i zapisu.

### QA-08 · Code Health widoków
`P3` · `L` · zależności: UI-03a
- `playtape_workspace.cpp`, `views/settings/recording_page.cpp`, `native_video_player.cpp`; dzielić na części QA-08a…
- Nie robić osobnej przebudowy tylko dla oceny: łączyć z kartami UI i sprawdzać `-TourOffscreen`.
- **Akceptacja:** [ ] dotknięty plik nie traci oceny i ma lepszą; [ ] zrzuty touru bez różnic poza zamierzonymi.
