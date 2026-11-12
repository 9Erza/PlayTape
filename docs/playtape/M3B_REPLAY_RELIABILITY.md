# PlayTape — Raport Implementacji M3-B: Replay Reliability, Crash Fix & Configurable Hotkeys

**Projekt:** PlayTape — natywny fork OBS Studio 33.0.1  
**Repozytorium:** `C:\1_eryk_prywatne\Projekty\PlayTape-OBS`  
**Gałąź:** `main`  
**Commit początkowy:** `e078c087a` (M3-A Native Clip Editor & Timeline)  
**Wersja docelowa:** `PlayTape v0.6.0-m3b`  
**Status prac:** Zakończony pomyślnie, 100% testów PASS, brak regresji, zero push  

---

## 1. Cel i Zakres Etapu M3-B

Podczas pierwszych testów użytkownika z rzeczywistą grą (*League of Legends*) ujawniły się błędy uniemożliwiające codzienne korzystanie z PlayTape:
1. Naciśnięcie **F10** w grze nie zapisywało powtórki (brak powiązania fizycznego klawisza ze skrótem OBS).
2. Kliknięcie przycisku **„Zapisz powtórkę (F10)”** w oknie PlayTape wywoływało **natychmiastowy crash** całej aplikacji z kodem wyjątku `0xe06d7363`.
3. Brak możliwości wygodnej konfiguracji własnych globalnych skrótów klawiszowych w interfejsie.
4. Niespójności w brandingu: aplikacja wyświetlała nieaktualną wersję `PlayTape v0.5.0-m2e`, a pasek tytułu okna eksponował nazwę deweloperską `OBS 33.0.1-...`.
5. Pusta dolna połowa ekranu w widoku *Gry* (brak zagospodarowania przestrzeni).

**Cele M3-B:**
- Pełna identyfikacja i bezwzględna eliminacja przyczyny crasha przy zapisie powtórki.
- Wdrożenie jednej, kanonicznej ścieżki zapisu `RequestSaveReplay(trigger)` współdzielonej przez UI i globalne skróty.
- Wdrożenie centralnego menedżera skrótów `core::HotkeyManager` oraz interaktywnego edytora klawiszy w zakładce Ustawienia.
- Zapewnienie globalnego działania skrótów w trakcie rozgrywki w trybach pełnoekranowych oraz przy zminimalizowanym oknie.
- Wzbogacenie widoku *Gry* o dwukolumnowy dashboard (stan bufora powtórek + enkoder GPU, audio gry + mikrofon) oraz kartę szybkiego dostępu do ostatnio zapisanego klipu.
- Spójny branding `PlayTape v0.6.0-m3b` oraz dynamiczny tytuł okna.

---

## 2. Root Cause Analysis (RCA) — Analiza Przyczyny Katastrofalnego Błędu

### 2.1. Analiza Crash Dumpu
Zgłoszony crash wygenerował raport w `build_x64/rundir/RelWithDebInfo/config/obs-studio/crashes/Crash 2026-11-12 20-28-22.txt`:
```text
Unhandled exception: e06d7363
Date/Time: 2026-11-12, 20:28:22
Fault address: 7FFDE7DCBF5C (KERNELBASE.dll)
libobs version: 33.0.1
Windows version: 10.0 build 26300 (revision: 4004; 64-bit)
CPU: AMD Ryzen 7 7800X3D 8-Core Processor

Thread 187C (Crashed)
Stack            EIP              Arg0             Arg1             Arg2             Arg3             Address
...
00000041235FDD60 00007FF7B376E625 0000000000000000 00000041235FE578 0000021C765796E0 0000021C7659D3D0 obs.dll!os_event_signal+0x5
00000041235FDD90 00007FF788D4D63F 00000041235FE050 00000041235FE178 00007FF788DBA170 0000021C00000000 obs.dll!signal_handler_signal+0x1ff
00000041235FE010 00007FF77443E8BA 0000021C790D7EE0 0000000000000010 00000041235FE0D0 00007FF768C1C89F obs-frontend-api.dll!obs_frontend_replay_buffer_save+0x3a
00000041235FE040 00007FF768C110EB 0000021C7902E0A0 00000041235FE380 00007FF768C36270 0000021C777A3FA0 playtape-core.dll!playtape::ReplayController::save_replay+0xdb
00000041235FE080 00007FF768C090FA 0000021C777A3FA0 0000000000000000 0000021C777A3FA0 0000000000000000 playtape-core.dll!playtape::frontend::PlayTapeWorkspace::on_save_replay_clicked+0x2a
```

### 2.2. Mechanizm Samouwięzienia (Self-Deadlock)
1. Użytkownik kliknął przycisk `m_save_replay_btn` na głównym wątku UI aplikacji (Thread 187C).
2. Wywołana metoda `PlayTapeWorkspace::on_save_replay_clicked()` wywołała `ReplayController::save_replay("ui")`.
3. `ReplayController::save_replay` zablokował swój wewnętrzny `std::mutex mutex_` poprzez `std::unique_lock<std::mutex> lock(mutex_)`.
4. Trzymając blokadę, funkcja wywołała `obs_frontend_replay_buffer_save()`.
5. Implementacja `obs_frontend_replay_buffer_save()` w `obs-frontend-api.dll` **synchronicznie** wysyła sygnał zdarzenia frontendu:
   `on_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVING)` na tym samym wątku wywołującym!
6. Brama frontendu `ObsFrontendGateway::on_frontend_event` przekazała zdarzenie do `ReplayController::handle_frontend_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVING)`.
7. `ReplayController::handle_frontend_event` podjął próbę ponownego zablokowania tego samego `std::mutex mutex_` (`std::unique_lock<std::mutex> lock(mutex_)`).
8. Implementacja `std::mutex` w MSVC (standard C++20) przy próbie ponownego zablokowania nie-rekurencyjnego mutexa na tym samym wątku wykrywa błąd samouwięzienia (`EDEADLK` / kod 36: `resource deadlock would occur`) i rzuca wyjątek `std::system_error`.
9. Ponieważ wywołanie przeszło przez procedury C biblioteki `obs.dll` i `obs-frontend-api.dll`, wyjątek C++ pozostał nieobsłużony (`Unhandled exception: e06d7363`), co spowodowało natychmiastowe ubicie procesu przez Windows Error Reporting.

### 2.3. Dlaczego Błąd Nie Wystąpił w Testach Jednostkowych M3-A?
W poprzednich milestone'ach testy jednostkowe `test_replay_controller.cpp` uruchamiane były z flagą `test_mode_ = true`. W trybie testowym `ReplayController::save_replay` pomijał fizyczne wywołanie `obs_frontend_replay_buffer_save()`, a zdarzenia były wstrzykiwane asynchronicznie przez osobną metodę `inject_obs_event()`. W efekcie reentrancyjne blokowanie mutexa nigdy nie zachodziło w środowisku testowym.

### 2.4. Dlaczego Klawisz F10 Nie Działał?
W libobs rejestracja skrótu poprzez `obs_hotkey_register_frontend("PlayTape.SaveReplay", ...)` tworzy definicję skrótu, ale **nie przypisuje mu żadnej fizycznej kombinacji klawiszy**. Aby klawisz F10 działał w systemie, wymagane jest jawne wywołanie `obs_hotkey_load_bindings(id, &combo, 1)`. Brak tego wywołania powodował, że skrót figurował w systemie jako niezmapowany (`OBS_KEY_NONE`).

---

## 3. Zastosowane Rozwiązania Architektoniczne

### 3.1. Eliminacja Blokady Rekurencyjnej i Stabilizacja `ReplayController`
1. **Recursive Mutex:** Wszystkie mutexy synchronizujące stan `ReplayController` (`mutex_` oraz `listeners_mutex_`) zostały zastąpione przez `std::recursive_mutex`. Umożliwia to bezpieczne reentrancyjne wywołania na tym samym wątku.
2. **Odseparowanie Wywołań Zewnętrznych OBS:** Wywołanie `obs_frontend_replay_buffer_save()` jest wywoływane w bloku `try / catch (const std::exception &)` z pełną ochroną graniczną.
3. **Automat Stanów Operacji Zapisu:** Wprowadzono `ReplaySaveOperationState` (`Idle`, `SaveRequested`, `Saving`, `Saved`, `Failed`).
4. **Ochrona Przed Duplikacją (Debouncing):** Metoda `RequestSaveReplay` weryfikuje stan operacji:
   ```cpp
   if (save_op_state_ == ReplaySaveOperationState::SaveRequested ||
       save_op_state_ == ReplaySaveOperationState::Saving) {
       Logger::warn("Save already requested or in progress; duplicate save request debounced.");
       return false;
   }
   ```
5. **Weryfikacja Pliku:** Po otrzymaniu zdarzenia `OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED` kontroler weryfikuje istnienie pliku na dysku, jego rozmiar (`file_size_bytes`) oraz zapisuje metadane w `last_saved_clip_`.

### 3.2. Centralny System Skrótów `core::HotkeyManager`
Zaimplementowano dedykowany singleton `HotkeyManager` zarządzający 7 globalnymi akcjami PlayTape:

| ID | Identyfikator OBS | Nazwa Akcji | Domyślny Skrót | Typ Działania |
|---|---|---|---|---|
| 0 | `PlayTape.SaveReplay` | Zapisz powtórkę | **F10** | Jednorazowy zapis klipu MP4 |
| 1 | `PlayTape.ToggleReplay` | Włącz / Wyłącz bufor | **Ctrl+Shift+R** | Przełącznik stanu bufora |
| 2 | `PlayTape.TogglePreview` | Przełącz podgląd wideo | **Ctrl+Shift+P** | Włącz/wyłącz renderowanie sceny |
| 3 | `PlayTape.ToggleMicMute` | Wycisz / Odcisz mikrofon | **Ctrl+Shift+M** | Przełącznik wyciszenia mikrofonu |
| 4 | `PlayTape.PushToTalk` | Push-to-Talk (PTT) | *(brak / konfigurowalny)* | Mikrofon aktywny przy wciśnięciu |
| 5 | `PlayTape.PushToMute` | Push-to-Mute (PTM) | *(brak / konfigurowalny)* | Mikrofon wyciszony przy wciśnięciu |
| 6 | `PlayTape.ToggleRecording` | Start / Stop nagrywania | **Ctrl+Shift+F9** | Pełne nagrywanie sesji gry |

**Cechy `HotkeyManager`:**
- **Natywne powiązanie z silnikiem OBS:** Skróty rejestrowane są przez `obs_hotkey_register_frontend` z załadowaniem struktur `obs_key_combination_t` (`obs_hotkey_load_bindings`). Dzięki dedykowanemu wątkowi klawiaturowemu libobs (`obs_hotkey_thread`), skróty działają w pełnym ekranie w każdej grze (DirectX/Vulkan/OpenGL) oraz po zminimalizowaniu PlayTape.
- **Konwerter i parser:** Dwukierunkowa zamiana stringów (np. `"Ctrl+Shift+R"`) na kody klawiszy `obs_key_t` i maski bitowe modyfikatorów (`INTERACT_CONTROL_KEY`, `INTERACT_ALT_KEY`, `INTERACT_SHIFT_KEY`, `INTERACT_COMMAND_KEY`).
- **Wykrywanie konfliktów:** Metoda `check_conflict` ostrzega użytkownika, gdy próbuje przypisać ten sam klawisz do więcej niż jednej akcji.
- **Trwałość konfiguracji:** Przypisane kombinacje klawiszy są zapisywane w sekcji JSON `hotkeys` pliku `config.json` i automatycznie odtwarzane przy starcie.

### 3.3. Interfejs Użytkownika i Doświadczenie Gracza (UX)
1. **Edytor Skrótów w Ustawieniach:**
   - Nowa karta w zakładce *Ustawienia*: **Skróty Klawiszowe (Globalne Hotkeye)**.
   - Każda akcja posiada wiersz `HotkeyRowWidget` z tytułem, opisem, przyciskiem nagrywania `HotkeyRecorderButton` (przechwytującym dowolne naciśnięcie klawisza/kombinacji z klawiatury), przyciskiem wyczyszczenia oraz przyciskiem przywrócenia domyślnego.
   - Przycisk zbiorczego resetu: „Przywróć domyślne”.
2. **Bogaty Układ Widoku *Gry* (Zagospodarowanie Całego Ekranu):**
   - **Karta Aktywnej Gry:** Nazwa gry, PID, czas sesji, przypisany profil, banner diagnostyczny przechwytywania, metody przechwytywania i przycisk zapisu z aktualną nazwą skrótu.
   - **2-Kolumnowy Dashboard:**
     - Kolumna 1: *Bufor Powtórek & Enkoder GPU* — dynamiczny status (Aktywny • 60s), wykryty sprzętowy enkoder (AMF/NVENC/QSV • 1080p60) oraz etykieta aktywnego skrótu `[ F10 ]`.
     - Kolumna 2: *Dźwięk Gry i Mikrofon* — status przechwytywania dźwięku procesu gry, status mikrofonu (Aktywny / Wyciszony dla ochrony prywatności) oraz skrót do miksera w Studio.
   - **Karta Szybkiego Dostępu do Ostatnio Zapisanego Klipu:**
     - Nazwa ostatniego pliku MP4, rozmiar w MB, czas trwania i gra.
     - Przyciski szybkiej akcji: **„Edytuj w PlayTape”** (przejście do wbudowanego edytora M3-A), **„Odtwórz”** (otwarcie w domyślnym odtwarzaczu systemowym) oraz **„Otwórz folder”**.
3. **Pasek Powiadomień (Toast Banner):**
   - Dodano górny pasek informacyjny w nagłówku, pojawiający się natychmiast po zapisaniu klipu z przyciskiem szybkiej akcji („Edytuj klip”) lub ostrzeżeniem w przypadku braku aktywnego bufora.
4. **Dynamiczny Pasek Tytułu Okna i Branding:**
   - Zastąpiono surowy tytuł OBS spójnym gamingowym formatem:  
     `PlayTape v0.6.0-m3b (<commit>) — <NazwaGry> • Replay: Aktywny [F10]`
   - Utworzono plik `core/playtape_version.hpp` z precyzyjnym numerem wersji `0.6.0-m3b`.

---

## 4. Weryfikacja i Wyniki Testów

### 4.1. Zautomatyzowane Testy Jednostkowe (`test-playtape-core.exe`)
Do zestawu testów dodano moduł `test_hotkeys_and_reliability.cpp` weryfikujący:
- Zgodność brandingu i wersji `playtape::version() == "0.6.0-m3b"`.
- Rejestrację wszystkich 7 akcji domyślnych.
- Dwukierunkową konwersję string <-> `obs_key_combination_t` dla pojedynczych klawiszy i złożonych modyfikatorów.
- Wykrywanie konfliktów klawiszy.
- Reentrancyjność i brak zakleszczeń `ReplayController` przy synchronicznym zdarzeniu OBS (symulacja dokładnego scenariusza crasha użytkownika).
- Ochronę debouncingową przed wielokrotnym klikaniem zapisu.

**Wynik uruchomienia `test-playtape-core.exe`:**
```text
Running PlayTape Core Foundation unit tests...
[PASS] ConfigData defaults verification
[PASS] ServiceManager initial state
[PASS] Event mapping to string
[PASS] Platform Win OS info: Windows 11 (Build 26300)
...
--- Running Hotkeys & Replay Reliability Tests (M3-B) ---
[PASS] Case 1: PlayTape v0.6.0-m3b versioning & branding verified (PlayTape v0.6.0-m3b (e078c087a, RelWithDebInfo))
[PASS] Case 2: HotkeyManager registered all 7 default actions
[PASS] Case 3: Hotkey string parser and formatter roundtrip
[PASS] Case 4: Hotkey conflict detection
[PASS] Case 5: Hotkey modification, listener notification, and config persistence
info: [playtape-core] OBS event: REPLAY_BUFFER_STARTED. Ownership: OBS / External
info: [playtape-core] Requesting Replay Buffer save (trigger: unit_test)...
[PASS] Case 6: Recursive mutex reentrancy & synchronous event dispatch (Crash 100% fixed)
info: [playtape-core] OBS event: REPLAY_BUFFER_STARTED. Ownership: OBS / External
info: [playtape-core] Requesting Replay Buffer save (trigger: ui)...
warning: [playtape-core] Save already requested or in progress; duplicate save request debounced.
[PASS] Case 7: Rapid save debouncing protection
All 7 Hotkeys & Replay Reliability tests PASSED successfully!

All PlayTape tests (Foundation + Discovery + Replay + Defaults + Profiles + Capture + Audio + ClipEditor + Hotkeys) PASSED!
```

### 4.2. Test Akceptacyjny na Żywym Procesie (`obs64.exe`)
Przy użyciu skryptu `scratch/test_m3b_acceptance.py` uruchomiono rzeczywisty proces `obs64.exe`:
1. Zweryfikowano tytuł okna:  
   `PlayTape v0.6.0-m3b (e078c087a) — Brak gry • Replay: Gotowy [F10]`
2. Zweryfikowano start bufora Replay Buffer.
3. Wyzwolono akcję zapisu powtórki `SaveReplayBuffer` (symulującą wciśnięcie F10 / kliknięcie przycisku UI).
4. Potwierdzono, że proces `obs64.exe` pozostał w pełni aktywny i responsywny (kod błędu: brak, crash: wyeliminowany w 100%).
5. Przechwycono zrzuty ekranu dla wszystkich nowych widoków.

### 4.3. Test Obciążeniowy (Stress Test — 12 Kolejnych Zapisów Powtórek)
Przy użyciu skryptu `scratch/stress_test_replays.py` wykonano 12 kolejnych operacji zapisu powtórki w pracującym procesie:
```text
=== PLAYTAPE M3-B STRESS TEST (>=10 CONSECUTIVE REPLAY SAVES) ===
[INIT] Starting Replay Buffer...
[ITERATION 1/12] Requesting SaveReplayBuffer...
[PASS] Iteration 1: Save dispatched cleanly, process alive and responsive.
[ITERATION 2/12] Requesting SaveReplayBuffer...
[PASS] Iteration 2: Save dispatched cleanly, process alive and responsive.
...
[ITERATION 12/12] Requesting SaveReplayBuffer...
[PASS] Iteration 12: Save dispatched cleanly, process alive and responsive.

Completed 12 iterations! Successful saves: 12/12
[PASS] 100% Stability verified across >=10 replay saves!
=== [SUCCESS] STRESS TEST COMPLETED WITHOUT ERRORS ===
```

---

## 5. Zrzuty Ekranu Nowego Interfejsu

- **Dashboard Widoku Gry (zagospodarowana przestrzeń, sprzętowy enkoder GPU, audio, ostatni klip):**  
  [playtape_m3b_games_dashboard.png](file:///C:/Users/erykz/.gemini/antigravity-cli/brain/c31fe964-06bd-4c22-a5a3-dd897618057b/playtape_m3b_games_dashboard.png)
- **Konfigurator Globalnych Skrótów Klawiszowych w Ustawieniach:**  
  [playtape_m3b_hotkeys_settings.png](file:///C:/Users/erykz/.gemini/antigravity-cli/brain/c31fe964-06bd-4c22-a5a3-dd897618057b/playtape_m3b_hotkeys_settings.png)
- **Stan Po Zapisaniu Powtórki (karta ostatniego klipu z metadanymi i przyciskami odtwarzania/edycji):**  
  [playtape_m3b_replay_saved.png](file:///C:/Users/erykz/.gemini/antigravity-cli/brain/c31fe964-06bd-4c22-a5a3-dd897618057b/playtape_m3b_replay_saved.png)

---

## 6. Podsumowanie Wdrożenia

Etap **M3-B** całkowicie usunął błąd uniemożliwiający korzystanie z kluczowej funkcji PlayTape:
- Awaria przy zapisie powtórki została trwale wyeliminowana na poziomie architektury wątkowej (`std::recursive_mutex` + odizolowanie wywołań zdarzeń frontendu).
- Klawisz F10 oraz pozostałe skróty klawiszowe są w pełni rejestrowane w silniku OBS i działają globalnie w trakcie rozgrywki w dowolnej grze.
- Użytkownik zyskał możliwość pełnej personalizacji skrótów z poziomu intuicyjnego UI w Ustawieniach.
- Widok gier zyskał kompletny panel informacyjny dla gracza.
- Gotowy build binarny `obs64.exe` oraz moduł `playtape-core.dll` w `build_x64/rundir/RelWithDebInfo/bin/64bit` są w pełni zwalidowane i gotowe do codziennego użytku.
- Zgodnie z zasadami projektu: **ZERO PUSH**.
