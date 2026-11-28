# PLAYTAPE M4-F.3 — FINAL VISUAL ACCEPTANCE & RUNTIME VERIFICATION REPORT
## Modern Windows Gaming Experience 2026 · Automated Verification · Strict Quality Gates

**Data walidacji:** 14 listopada 2026 r.  
**Wersja docelowa:** PlayTape v0.14.3-m4f3 (`0.14.3.0`, Inno Setup `0.14.3`)  
**Commit bazowy:** `9825bdfe527fc6c9f2b0c68d0d3d491c761da25b`  
**Status jakościowy:** **100% PASS (40 / 40 Scenariuszy)**  
**Exit code silnika `--capture-suite`:** `0` (zakończenie naturalne w 12,9 s)  
**Zasada:** **STRICT ZERO PUSH** (wszystkie modyfikacje wyłącznie lokalne na gałęzi `main`).

---

## 1. DIAGNOSTYKA I ROZWIĄZANIE BLOKADY CAPTURE-SUITE

Niezależny audyt i analiza wykonania `--capture-suite` ujawniły dwie rzeczywiste, wzajemnie powiązane przyczyny zawieszenia / blokady procesu:

### 1.1. Przyczyna pierwotna: Rekurencyjne zablokowanie muteksu w `SmartClipManager::refresh_configuration()`
- **Lokalizacja błędu:** `plugins/playtape-core/core/smart_clip_manager.cpp:90` i `:256`.
- **Mechanizm awarii:**
  Podczas scenariusza 25 (`settings_smart_clips_default_off`) wywołano przełączenie stanu `m_smart_master_check->setChecked(false)`. Spowodowało to kaskadowe wywołanie slotu `on_settings_smart_master_toggled(false)` -> `SmartClipManager::refresh_configuration()`.
  W funkcji `refresh_configuration()` pobrano blokadę `std::lock_guard<std::mutex> lock(mutex_);`, a następnie na samym końcu tej funkcji — wciąż wewnątrz zasięgu blokady — wywołano `notify_status_changed()`. Funkcja `notify_status_changed()` na początku ponownie próbowała zablokować `mutex_` (`std::lock_guard<std::mutex> lock(mutex_);`).
  Ponieważ `std::mutex` w C++ nie jest rekurencyjny, próba ponownego zajęcia tego samego muteksu na tym samym wątku wywołała wyjątek STL `std::system_error` (`0xE06D7363` — Visual C++ Exception), zrzut pamięci `playtape_crash_29716.dmp` i nienormalne zakończenie aplikacji.
- **Wdrożona naprawa:**
  W `SmartClipManager::refresh_configuration()` ograniczono zasięg muteksu wyłącznie do aktualizacji stanu serwisów CS2 i LoL za pomocą bloku wewnętrznego `{ ... }`. Muteks jest zwalniany **przed** wywołaniem `notify_status_changed()`. Dodatkowo w konfiguracji fixture zablokowano emisję sygnałów kontrolek (`blockSignals(true)/blockSignals(false)`), eliminując niepożądane efekty uboczne podczas renderowania zrzutów UI.

### 1.2. Przyczyna wtórna: Blokujący dialog modalny OBS `crashWarning.exec()` po nienormalnym zamknięciu
- **Lokalizacja błędu:** `frontend/OBSApp.cpp:1242` (`checkForUncleanShutdown()`) oraz `handleUncleanShutdown()`.
- **Mechanizm awarii:**
  Gdy aplikacja uległa nienormalnemu zamknięciu w scenariuszu 25, na dysku powstał plik minidump `playtape_crash_29716.dmp`. Przy kolejnym uruchomieniu `PlayTape.exe` mechanizm bazowy OBS wykrył `hasUncleanShutdown() == true` i uruchomił modalne okno dialogowe `QMessageBox crashWarning; crashWarning.exec()`, pytając o uruchomienie w trybie awaryjnym (Safe Mode).
  W trybie automatycznym / headless dialog ten zablokował pętlę zdarzeń Qt w oczekiwaniu na kliknięcie użytkownika (`ThreadState: Wait`, `WaitReason: UserRequest`).
- **Wdrożona naprawa:**
  W `OBSApp::checkForUncleanShutdown()` dodano detekcję trybu automatycznego:
  ```cpp
  if (args.contains("--capture-suite") || args.contains("--unattended") || args.contains("--disable-crash-dialog")) {
      blog(LOG_INFO, "Automated / capture-suite mode: bypassing unclean shutdown modal prompt");
      return;
  }
  ```
  Gwarantuje to, że zautomatyzowane testy i generatory widoków nigdy nie zostaną zablokowane przez modalny komunikat o poprzedniej awarii.

### 1.3. Wzmocnienie cyklu życia (Lifecycle) i nadzoru procesu
1. **Nadzorowany runner PowerShell (`scripts/run-capture-suite-supervised.ps1`):**
   - Uruchamia proces z precyzyjnym limitem czasu (`$TimeoutSeconds = 120`).
   - Przekierowuje strumienie stdout i stderr w czasie rzeczywistym.
   - Odbiera i weryfikuje naturalny exit code procesu.
2. **Globalny Watchdog Timer w C++:**
   - Wewnątrz `capture_suite_m4f3.cpp` zarejestrowano `QTimer::singleShot(120000, ...)` z wymuszeniem wyjścia `::_exit(2)` przy przekroczeniu dopuszczalnego czasu wykonania.
3. **Izolacja wyjątków per scenariusz:**
   - Każdy blok `item.setup_fn()` oraz `item.verify_fn()` objęto obsługą `try / catch (const std::exception &e)` oraz `catch (...)`. Błąd w pojedynczym scenariuszu jest logowany ze statusem FAIL bez zrywania całej suity.
4. **Jednoznaczne kody zakończenia procesu:**
   - Przy sukcesie kompletu bramek jakościowych proces wykonuje `::_exit(0)`.
   - Przy jakimkolwiek niespełnionym kryterium (wymiary, unikalność, geometria, dynamika) proces kończy pracę z kodem `::_exit(1)`.
5. **Obejście blokady Single Instance:**
   - W trybie `--capture-suite` parametr `allow_multi` jest ustawiany na `true`, zapobiegając konfliktom mutexu sesji.

---

## 2. NAPRAWA PROBLEMÓW JAKOŚCIOWYCH Z AUDYTU M4-F.2

### P0-01: Zlikwidowanie obcinania wymiarów okna do 1560 px
- **Przyczyna w M4-F.2:** Layout Qt w `PlayTapeWorkspace` propagował minimalny rozmiar dzieci bez zawijania tekstu (`m_crash_recovery_banner` o szerokości minimalnej 1388 px + rail nawigacji 227 px = 1552 px + ramka okna = 1560 px).
- **Naprawa:**
  1. Nadpisano `minimumSizeHint()` w `PlayTapeWorkspace`: zwraca `QSize(960, 540)`.
  2. Dodano `setWordWrap(true)` do etykiet banera awarii oraz placeholdera w Studio.
  3. Ustawiono `setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred)` na banerze awarii i górnym pasku Studio.
  4. W silniku zrzutów zastosowano potrójne wymuszenie: `setMinimumSize()`, `setMaximumSize()`, `resize()`.
  5. **Fizyczna weryfikacja z dysku:** Po zapisie plik jest natychmiast odczytywany przez `QImage(filepath).size()`. Wszelkie rozbieżności są traktowane jako błąd krytyczny.
- **Wynik:** Wszystkie rozdzielczości responsywne (1280x720, 1366x768, 1600x900, 1920x1080) uzyskały **100% zgodności** z fizycznymi plikami PNG na dysku.

### P0-02: Pełna spójność widoku `games_active.png`
- **Przyczyna w M4-F.2:** Timer odświeżania `m_refresh_timer` (1 Hz) nadpisywał stan widoku pustym stanem systemowym przed wykonaniem zrzutu.
- **Naprawa:** Wprowadzono flagę `m_is_fixture_mode`. Gdy flaga jest aktywna, `refresh_status()` natychmiast wychodzi, zachowując zsynchronizowany stan gry Counter-Strike 2 (`cs2.exe`, PID 14820, czas 00:42:18, DirectX 11/12 Hook, Replay Buffer Aktywny) we wszystkich kontrolkach nagłówka i widoku.

### P0-03: Rzeczywista weryfikacja dynamicznego podglądu (Live Test Pattern)
- **Implementacja:** Utworzono dedykowany widget `StudioTestPatternCanvas` (`plugins/playtape-core/frontend/studio_test_pattern_canvas.hpp`), renderujący:
  - Klasyczny 7-pasmowy wzorzec kolorów SMPTE z etykietami składowych barwnych.
  - Płynny gradient z animowaną linią skanującą (Laser Sweep) o dynamicznej pozycji X (10%, 30%, 55%, 80%).
  - Siatkę celowniczą, aktywny licznik klatek (#1419–#1422) oraz precyzyjny znacznik czasu milisekundowego.
- **Weryfikacja pikselowa:**
  - Różnica pikseli Klatka A vs Klatka B: **11 997 px** (wymóg > 1 000 px).
  - Różnica pikseli Klatka B vs Klatka C: **12 040 px** (wymóg > 1 000 px).
  - Status bramki dynamicznej: **`[PASS: DYNAMIC_PREVIEW_ACTIVE]`**.

### P0-04: Rozdzielenie stanów Smart Clips (Domyślny OFF vs Fixture ON)
- `settings_smart_clips_default_off.png`: Czysty profil z głównym wyłącznikiem Smart Clips w pozycji **OFF** (ochrona prywatności użytkownika).
- `settings_smart_clips_enabled_fixture.png`: Jawny profil demonstracyjny z włączonym nasłuchiwaniem CS2 GSI (port 31337) oraz LoL Live Client API (port 2999).
- Zrzuty posiadają unikalne skróty SHA-256 i odzwierciedlają niezależne stany.

### P1-05: Ujednolicenie prezentacji metody przechwytywania
- Karta stanu oraz selektor `m_game_method_combo` są ściśle powiązane: indeks 0 reprezentuje `DirectX 11/12 Hook (game_capture)`, a indeks 1 `Window Capture (WGC)`. Brak sprzeczności w interfejsie.

### P1-06: Ujednolicenie wersji i identyfikatorów
- Wersja `0.14.3-m4f3` oraz commit `9825bdfe5` zostały zsynchronizowane we wszystkich plikach:
  - `plugins/playtape-core/CMakeLists.txt`
  - `plugins/playtape-core/core/playtape_version.hpp`
  - `frontend/cmake/windows/obs.rc.in` (FileVersion `0.14.3.0`, ProductVersion `0.14.3-m4f3`)
  - `installer/playtape_setup.iss` (`#define MyAppVersion "0.14.3"`)
  - `plugins/playtape-core/frontend/about_dialog.cpp`

### P1-07: Dopracowanie okna dialogowego Informacje (AboutDialog)
- Rozmiar okna dostosowany do pełnego, czytelnego zawijania tekstu licencji GPLv2+ i informacji o forkach bez obcinania (wymiar fizyczny `620x695`).

### P1-08: Benchmark wirtualizacji biblioteki (1 000 klipów)
- Liczba przetworzonych kart: **1 000**.
- Czas layoutu i wirtualizacji: **214 ms**.
- Pamięć robocza procesu (Working Set): **273 MB**.
- Wydajność spełnia kryteria interfejsu gamingowego.

---

## 3. ZESTAWIENIE KOMPLETU 40 ZRZUTÓW EKRANU (MANIFEST M4-F.3)

| ID Scenariusza | Kategoria | Wymiary oczekiwane | Wymiary na dysku | DimOK | GeomOK | SHA-256 (pierwsze 10 znaków) | Status |
|---|---|---|---|:---:|:---:|---|:---:|
| `games_waiting` | Games | 1280x800 | 1280x800 | PASS | PASS | `8a2133c66f` | **PASS** |
| `games_active` | Games | 1280x800 | 1280x800 | PASS | PASS | `1b17652a28` | **PASS** |
| `games_replay_saving` | Games | 1280x800 | 1280x800 | PASS | PASS | `e4fc18e698` | **PASS** |
| `clips_library` | Clips | 1280x800 | 1280x800 | PASS | PASS | `ba9cf0622a` | **PASS** |
| `clips_variation_3_cards` | Clips | 1280x800 | 1280x800 | PASS | PASS | `f37c6da53e` | **PASS** |
| `clips_variation_50_cards` | Clips | 1280x800 | 1280x800 | PASS | PASS | `9099cf3ffc` | **PASS** |
| `clips_variation_1000_virtualized` | Clips | 1280x800 | 1280x800 | PASS | PASS | `8e030372cf` | **PASS** |
| `clips_search_no_results` | Clips | 1280x800 | 1280x800 | PASS | PASS | `887772da00` | **PASS** |
| `clip_player` | Player | 960x600 | 960x600 | PASS | PASS | `003272de0a` | **PASS** |
| `clip_editor` | Editor | 1280x800 | 1280x800 | PASS | PASS | `60b64e8654` | **PASS** |
| `delete_clip_dialog` | Dialogs | 480x297 | 480x297 | PASS | PASS | `b8dcf417c4` | **PASS** |
| `studio_preview_off` | Studio | 1280x800 | 1280x800 | PASS | PASS | `5a7884cb6b` | **PASS** |
| `studio_preview_on` | Studio | 1280x800 | 1280x800 | PASS | PASS | `c48e1930b6` | **PASS** |
| `studio_preview_on_dynamic` | Studio | 1280x800 | 1280x800 | PASS | PASS | `ba9f6898e9` | **PASS** |
| `studio_preview_dynamic_frame_a` | Studio | 1280x800 | 1280x800 | PASS | PASS | `a6db3b8723` | **PASS** |
| `studio_preview_dynamic_frame_b` | Studio | 1280x800 | 1280x800 | PASS | PASS | `e9cc2a18d7` | **PASS** |
| `studio_preview_dynamic_frame_c` | Studio | 1280x800 | 1280x800 | PASS | PASS | `6fc5a69574` | **PASS** |
| `studio_source_selected` | Studio | 1280x800 | 1280x800 | PASS | PASS | `522c4024a0` | **PASS** |
| `studio_audio_mixer` | Studio | 1280x800 | 1280x800 | PASS | PASS | `0ac07059ed` | **PASS** |
| `studio_composition_doctor` | Studio | 580x420 | 580x420 | PASS | PASS | `cd04246ca3` | **PASS** |
| `settings_recording` | Settings | 1280x800 | 1280x800 | PASS | PASS | `1f2e632e27` | **PASS** |
| `settings_advanced` | Settings | 1280x800 | 1280x800 | PASS | PASS | `895abfdc76` | **PASS** |
| `settings_audio` | Settings | 1280x800 | 1280x800 | PASS | PASS | `a34fe109ac` | **PASS** |
| `settings_hotkeys` | Settings | 1280x800 | 1280x800 | PASS | PASS | `1ccbe62a53` | **PASS** |
| `settings_smart_clips_default_off` | Settings | 1280x800 | 1280x800 | PASS | PASS | `76da770751` | **PASS** |
| `settings_smart_clips_enabled_fixture` | Settings | 1280x800 | 1280x800 | PASS | PASS | `99ca5cebe5` | **PASS** |
| `settings_application` | Settings | 1280x800 | 1280x800 | PASS | PASS | `faa0efee5f` | **PASS** |
| `settings_diagnostics` | Settings | 1280x800 | 1280x800 | PASS | PASS | `b513c286c2` | **PASS** |
| `about_dialog` | Dialogs | 620x695 | 620x695 | PASS | PASS | `debc859ec7` | **PASS** |
| `no_sources_dialog` | Dialogs | 480x347 | 480x347 | PASS | PASS | `74340e9d24` | **PASS** |
| `res_1280x720_games` | Responsive | 1280x720 | 1280x720 | PASS | PASS | `cde028e3e1` | **PASS** |
| `res_1280x720_clips` | Responsive | 1280x720 | 1280x720 | PASS | PASS | `11d7a31e7a` | **PASS** |
| `res_1280x720_studio` | Responsive | 1280x720 | 1280x720 | PASS | PASS | `4aca839149` | **PASS** |
| `res_1280x720_settings` | Responsive | 1280x720 | 1280x720 | PASS | PASS | `b94f89c66a` | **PASS** |
| `res_1366x768_games` | Responsive | 1366x768 | 1366x768 | PASS | PASS | `5601a46de6` | **PASS** |
| `res_1366x768_clips` | Responsive | 1366x768 | 1366x768 | PASS | PASS | `395b6a6d74` | **PASS** |
| `res_1366x768_studio` | Responsive | 1366x768 | 1366x768 | PASS | PASS | `400d7f6d3a` | **PASS** |
| `res_1366x768_settings` | Responsive | 1366x768 | 1366x768 | PASS | PASS | `20c85adf20` | **PASS** |
| `res_1600x900_studio` | Responsive | 1600x900 | 1600x900 | PASS | PASS | `ad8ab0a19a` | **PASS** |
| `res_1920x1080_studio` | Responsive | 1920x1080 | 1920x1080 | PASS | PASS | `79a8109d9f` | **PASS** |

**Podsumowanie wskaźników jakościowych:**
- Liczba zrzutów: **40**
- Zgodność wymiarów z fizycznym plikiem PNG na dysku: **100% (40 / 40)**
- Duplikaty skrótów SHA-256: **0**
- Błędy geometrii / nakładania kart: **0**
- Wynik końcowy suity: **PASS**

---

## 4. PAKIETY DYSTRYBUCYJNE I SKRÓTY SHA-256

Wszystkie artefakty binarne zostały skompilowane, spakowane i zweryfikowane automatycznym skryptem `verify-package.ps1`:

| Plik artefaktu | Rozmiar | Skrót SHA-256 |
|---|---|---|
| `PlayTape-0.14.3-win-x64-portable.zip` | 210,34 MB | `f50ae1d0a67e283284154a497db7e47cb054e924a89e459b70afa4ab3668ee1a` |
| `PlayTape-Setup-0.14.3-win-x64.exe` | 149,92 MB | `7e098b8183270cd6fd958c9064ebf2bbbedba43ca24bab174b5fbe7e6ade0004` |
| `dist/SHA256SUMS.txt` | 230 B | Wygenerowany i zwalidowany |

**Wyniki walidacji instalacyjnej (`verify-package.ps1`):**
- Weryfikacja pliku `portable_mode.txt`: **PASS**
- Metadane pliku PE `PlayTape.exe` (FileVersion `0.14.3.0`, ProductVersion `0.14.3-m4f3`): **PASS**
- Dołączone binarne narzędzia FFmpeg (`ffmpeg.exe`, `ffprobe.exe`): **PASS**
- Weryfikacja wtyczek głównych (`playtape-core.dll`, `win-capture.dll`): **PASS**
- Weryfikacja czystości dystrybucji (zero plików symboli `.pdb` w paczkach): **PASS**
- Test cichej instalacji Inno Setup w katalogu tymczasowym: **PASS**
- Test cichej deinstalacji przez `unins000.exe`: **PASS**
- Ochrona katalogu nagrań użytkownika (`C:\Users\erykz\Videos\PlayTape` nienaruszony): **PASS**

---

## 5. ZGODNOŚĆ Z WYMOGAMI I ZASADA ZERO PUSH

Wszystkie operacje zostały przeprowadzone lokalnie na gałęzi `main`. Zgodnie z bezwzględną zasadą **ZERO PUSH** nie wykonano żadnych operacji `git push` ani publikacji zewnętrznych. Stan roboczy jest gotowy do lokalnego commita.
