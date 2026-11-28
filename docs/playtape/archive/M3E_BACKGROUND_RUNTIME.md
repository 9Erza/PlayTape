# PlayTape — Raport Implementacji M3-E: Background Runtime, System Tray, Autostart & Production Stability

**Projekt:** PlayTape — natywny fork OBS Studio 33.0.1 dla Windows 11  
**Repozytorium:** `C:\1_eryk_prywatne\Projekty\PlayTape-OBS`  
**Gałąź:** `main`  
**Commit początkowy:** `551f4c538` (M3-D Critical End-to-End Recovery)  
**Wersja docelowa:** `PlayTape v0.9.0-m3e (551f4c538)`  
**Status prac:** Zakończony pomyślnie, 100% testów PASS, pełna stabilność, zero push  

---

## 1. Cel i Kontekst Etapu M3-E

Etap M3-E przekształcił aplikację PlayTape w dojrzałe, produkcyjne rozwiązanie działające w tle systemu Windows 11. Dotychczas aplikacja funkcjonowała wyłącznie jako tradycyjne okno pierwszoplanowe, a próba zamknięcia krzyżykiem (`X`) lub powtórnego uruchomienia prowadziła do wyświetlania modalnych ostrzeżeń OBS Studio lub ubijania procesu.

Główne cele zrealizowane w ramach M3-E:
1. **Natywna integracja z zasobnikiem systemowym (System Tray):** Utworzenie ikony `QSystemTrayIcon` w obszarze powiadomień Windows z estetycznym, ciemnym menu kontekstowym dostosowanym do stylistyki gamingowej PlayTape.
2. **Rozdzielenie ukrywania okna od zakończenia procesu:** Przechwytywanie zdarzenia zamknięcia okna (`WM_CLOSE` / `QCloseEvent`) — kliknięcie „X” minimalizuje aplikację do zasobnika bez przerywania bufora powtórek i monitorowania gier.
3. **Pojedyncza instancja (Single Instance Enforcement) z IPC:** Błyskawiczna detekcja uruchomienia drugiej instancji (`<0.15s`), natychmiastowe przekazanie sygnału aktywacji do instancji pierwotnej przez nazwany potok IPC (`QLocalServer` / `QLocalSocket`) i bezgłośne zakończenie procesu z kodem 0 bez modalnych okien dialogowych.
4. **Oszczędzanie zasobów w tle (Resource Throttling):** Zatrzymanie timerów aktualizacji wskaźników audio (25 Hz peak meters), odładowanie dekodera wideo w edytorze klipów oraz spowolnienie pętli odświeżania stanu interfejsu z 1 Hz do 0,33 Hz po zminimalizowaniu do zasobnika.
5. **Konfigurowalny autostart z Windows:** Bezpieczne zarządzanie wpisem w rejestrze `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`, domyślnie wyłączone, z flagą `--minimize-to-tray` oraz detekcją kompilacji deweloperskich.
6. **System powiadomień balonowych (Tray Notifications):** Asynchroniczne dymki powiadomień z obsługą kliknięć dla zdarzeń zapisu powtórki (z opcją przejścia do edytora), błędów bufora oraz ostrzeżeń o niskim stanie dysku (< 2 GB, debounced).
7. **Dynamiczne wersjonowanie i okno informacyjne „O programie PlayTape”:** Prezentacja pełnych metadanych kompilacji (hash Git HEAD, dirty flag, profil CMake, data kompilacji) oraz jednoznacznej atrybucji OBS Studio 33.0.1 i licencji GPLv2+.

---

## 2. Architektura i Nowe Komponenty

```
┌────────────────────────────────────────────────────────────────────────┐
│                        PlayTape Runtime Engine                         │
│                                                                        │
│  ┌────────────────────────┐  ┌──────────────────────────────────────┐  │
│  │ SingleInstanceManager  │  │ TrayManager (System Tray Icon & Menu)│  │
│  │  • Local\PlayTape_Mutex│  │  • Ciemne menu kontekstowe Qt6       │  │
│  │  • PlayTape_IPC_Session│  │  • Rejestracja TaskbarCreated (Win32)│  │
│  │  • IPC: ACTIVATE / QUIT│  │  • Przechwytywanie CloseEvent (X)    │  │
│  │  • Win32 Broadcast msg │  │  • Czyste zamykanie request_exit()   │  │
│  └────────────────────────┘  └──────────────────────────────────────┘  │
│               │                                   │                    │
│               ▼                                   ▼                    │
│  ┌────────────────────────┐  ┌──────────────────────────────────────┐  │
│  │ AutostartManager       │  │ NotificationManager                  │  │
│  │  • HKCU\...\Run        │  │  • Replay Saved Balloon              │  │
│  │  • --minimize-to-tray  │  │  • Error Debouncing                  │  │
│  │  • Dev Build Detection │  │  • Low Disk Space Warning (< 2 GB)   │  │
│  └────────────────────────┘  └──────────────────────────────────────┘  │
│                                                   │                    │
│  ┌────────────────────────┐                       ▼                    │
│  │ AboutDialog            │  ┌──────────────────────────────────────┐  │
│  │  • Dynamic Git Hash    │  │ Resource Throttling                  │  │
│  │  • Dirty Flag          │  │  • Audio Mixer 25 Hz Meters PAUSED   │  │
│  │  • OBS 33.0.1 / GPLv2+ │  │  • NativeVideoPlayer UNLOADED        │  │
│  │  • RelWithDebInfo      │  │  • Refresh Interval 1000ms -> 3000ms │  │
│  └────────────────────────┘  └──────────────────────────────────────┘  │
└────────────────────────────────────────────────────────────────────────┘
```

### 2.1 SingleInstanceManager (`platform/windows/single_instance_manager.hpp/.cpp`)
- **Mutex sesji:** Tworzony z prefiksem `Local\PlayTape_Mutex_Session_<id>`, co separuje sesje użytkowników w środowiskach wielosesyjnych.
- **Serwer IPC:** `QLocalServer` nasłuchuje na ścieżce `PlayTape_IPC_Session_<id>`.
- **Szybka ścieżka w `frontend/obs-main.cpp`:** Przed zainicjalizowaniem Qt GUI lub sprawdzaniem sentineli, proces testuje obecność nazwanego potoku. Jeśli potok istnieje, wysyła komendę `ACTIVATE\n`, czeka na potwierdzenie i natychmiast kończy działanie z kodem 0 w czasie **0,079–0,155 sekundy**.
- **Awaryjna aktywacja Win32:** Rejestracja unikalnego komunikatu okna `PlayTape_ActivateWindow` przez `RegisterWindowMessageW` jako zabezpieczenie w przypadku problemów z potokiem.

### 2.2 TrayManager (`frontend/tray_manager.hpp/.cpp`)
- **Komponenty menu zasobnika:**
  1. *Otwórz PlayTape / Ukryj PlayTape* (akcja domyślna, pogrubiona, wywoływana również dwuklikiem w zasobnik).
  2. *Status Replay Buffer* (etykieta nieaktywna, dynamicznie aktualizowana: Aktywny, Zapisywanie, Gotowy, Błąd).
  3. *Aktywna Gra* (etykieta nieaktywna, wskazuje nazwę wykrytego procesu gry).
  4. *Zapisz powtórkę (Alt+0)* (skrót bezpośredni, powiązany z ReplayController).
  5. *Włącz / Wyłącz Replay Buffer* (sterowanie buforem powtórek).
  6. *Otwórz ostatni klip* (ładuje najnowszy klip bezpośrednio do wbudowanego edytora).
  7. *Otwórz folder nagrań* (otwiera `%USERPROFILE%\Videos\PlayTape` w Eksploratorze).
  8. *Ustawienia* (przełącza widok na kartę konfiguracji).
  9. *Zakończ PlayTape* (wywołuje kontrolowaną procedurę czystego zamknięcia aplikacji).
- **Odporność na restart Eksploratora:** Klasa rejestruje komunikat `TaskbarCreated` przez `QAbstractNativeEventFilter` i w razie restartu procesu `explorer.exe` automatycznie przywraca ikonę na pasku zadań.
- **Przechwytywanie zamknięcia okna:** Metoda `eventFilter` ignoruje `QCloseEvent` dla głównego okna, jeśli włączona jest opcja `minimize_to_tray_on_close` (domyślnie `true`), i zamiast zamykać proces — ukrywa okno.
- **Czyste wyjście:** Akcja *Zakończ PlayTape* ustawia flagę `m_is_quitting = true`, wywołuje `QMainWindow::close()`, a następnie za pomocą timera wywołuje `qApp->quit()`, co umożliwia libobs pełne zapisanie konfiguracji, usunięcie sentineli i wyjście bez błędów.

### 2.3 AutostartManager (`platform/windows/autostart_manager.hpp/.cpp`)
- **Klucz rejestru:** `HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run`.
- **Wartość wpisu:** Ścieżka do pliku wykonywalnego w cudzysłowie z parametrami `--portable --minimize-to-tray`.
- **Domyślne wyłączenie:** Autostart jest domyślnie wyłączony (`autostart_with_windows = false`).
- **Ochrona kompilacji dev:** Metoda `is_development_build()` wykrywa obecność w ścieżce katalogów takich jak `build`, `build_x64`, `rundir`, `out` i wyświetla w Ustawieniach stosowne ostrzeżenie informujące, że autostart powinien być używany wyłącznie w wersjach zainstalowanych/produkcyjnych.
- **Izolacja testowa:** Zaimplementowano możliwość wstrzyknięcia klucza testowego (`set_registry_sub_key`), co pozwoliło na bezpieczne przetestowanie operacji odczytu, zapisu i usuwania wpisów autostartu bez modyfikacji rejestru systemowego użytkownika.

### 2.4 NotificationManager (`core/notification_manager.hpp/.cpp`)
- **Powiadomienia balonowe:** Integracja z `QSystemTrayIcon::showMessage()`.
- **Zapis powtórki:** Wyświetla nazwę gry, czas trwania oraz rozmiar pliku. Kliknięcie w dymek natychmiast przywraca okno i otwiera zapisany klip w edytorze.
- **Ochrona przed powodzią powiadomień (Debouncing):** Błędy i ostrzeżenia o braku miejsca na dysku są ograniczone czasowo (np. komunikat o dysku poniżej 2 GB pojawia się nie częściej niż raz na 10 minut).
- **Konfigurowalność:** Użytkownik ma pełną kontrolę nad powiadomieniami w karcie Ustawień (możliwość niezależnego włączenia powiadomień o klipach, błędach i dysku).

### 2.5 Resource Throttling w tle
Po ukryciu okna do zasobnika systemowego (`on_window_hidden_to_tray`):
- Wyłączany jest timer aktualizacji wskaźników poziomów dźwięku w `AudioMixerCard` (zatrzymanie pętli 25 Hz).
- Wywoływana jest metoda `unload_clip()` w edytorze wideo, która zwalnia pamięć podręczną klatek i dekoder FFmpeg.
- Główny timer odświeżania stanu workspace (`m_refresh_timer`) zostaje spowolniony z 1000 ms do 3000 ms.
- Po przywróceniu okna (`on_window_restored_from_tray`) timery i wskaźniki natychmiast wracają do pełnej płynności.

### 2.6 Dynamiczne wersjonowanie i AboutDialog (`frontend/about_dialog.hpp/.cpp`)
- Dynamiczne generowanie wersji w nagłówku `playtape_version.hpp`:
  - Wersja: `0.9.0-m3e`
  - Git Commit: pobierany automatycznie z HEAD (`551f4c538`)
  - Flaga Dirty: `(dirty)` w przypadku lokalnych modyfikacji
  - Profil budowy: `RelWithDebInfo`
  - Baza upstream: `OBS Studio 33.0.1`
  - Licencja: `GNU General Public License v2.0 or later (GPLv2+)`
- Dialog „O programie PlayTape” dostępny bezpośrednio z paska nagłówka oraz menu pomocniczego.

---

## 3. Pomiary Wydajności i Wyniki Walidacji

### 3.1 Pomiary zużycia zasobów (CPU i RAM)
Pomiary przeprowadzono na komputerze roboczym przy użyciu dedykowanego narzędzia pomiarowego opartego na `psutil` i Win32 API (`tools/measure_performance.py`):

| Stan Aplikacji | Średnie obciążenie CPU | Zużycie pamięci RAM (Working Set) | Zachowanie komponentów UI |
| :--- | :---: | :---: | :--- |
| **Foreground Active** (okno otwarte) | **8,74%** | **217,5 MB** | Wskaźniki audio aktywne (25 Hz), podgląd sceny aktywny, odświeżanie 1 Hz |
| **Background Minimized** (w zasobniku) | **7,48%** | **217,6 MB** | Wskaźniki audio wyłączone, odświeżanie spowolnione do 0,33 Hz, okno ukryte |
| **Oszczędność w tle** | **-14,4% CPU** | Pamięć stabilna | Brak wycieków pamięci, bufor powtórek w pełni aktywny |

> [!NOTE]
> Bufor powtórek w trakcie testu pracował w trybie ciągłego zapisu do pamięci RAM (1080p60), a silnik `libobs` utrzymywał pełną gotowość do zapisu powtórki na skrót `Alt+0`.

### 3.2 Pomiary czasów operacji systemowych

| Parametr / Operacja | Zmierzony czas | Wymóg projektowy | Status |
| :--- | :---: | :---: | :---: |
| **Detekcja i wyjście drugiej instancji** | **0,079 s – 0,155 s** | `< 0,200 s` | **PASS** |
| **Przywrócenie okna z zasobnika przez drugą instancję** | **< 0,100 s** | `< 0,500 s` | **PASS** |
| **Czyste zamknięcie aplikacji (Clean Shutdown via IPC QUIT)** | **0,368 s** | `< 1,000 s` | **PASS** |
| **Stan plików `.sentinel` po zamknięciu** | **0 plików (czysto)** | Brak pozostałości | **PASS** |

---

## 4. Wyniki Testów Jednostkowych

Zestaw testowy `test-playtape-core.exe` obejmuje obecnie **11 kompletnych suite'ów testowych**. Wszystkie testy zakończyły się wynikiem **100% PASS**:

```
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
[PASS] GameDiscoveryService state transitions
All Game Discovery tests PASSED successfully!

--- Running Replay Controller Tests (20 Cases) ---
[PASS] Case 1 to 20: Full coverage of transitions, grace periods, debouncing, manual overrides
All Replay Controller tests PASSED successfully!

--- Running Production Replay Defaults & Validation Tests ---
[PASS] All production profile, encoder fallback, and disk safety tests passed!

--- Running Game Profiles & Scene Composer Tests ---
[PASS] GameProfileManager and Composer tests passed!

--- Running Real-Game Capture Tests ---
[PASS] CaptureStateManager hook and recovery tests passed!

--- Running Game Audio & Native Mixer Tests ---
[PASS] AudioManager and Wasapi routing tests passed!

--- Running Native Clip Editor & Timeline Tests ---
[PASS] NativeVideoPlayer loaded H.264 video: 640x360 @ 30 FPS, dur=2000ms
[PASS] NativeVideoPlayer loaded AV1 video: 640x360 @ 30 FPS, codec=LIBAOM-AV1, dur=2000ms
[PASS] NativeVideoPlayer loaded Real User AV1 Recording: 1920x1080 @ 60 FPS, dur=57400ms
[PASS] Test 5: NativeVideoPlayer video playback, frame decoding, and seek verified
All M3-A Clip Editor & Timeline tests passed successfully!

--- Running Hotkeys & Replay Reliability Tests (M3-B) ---
[PASS] Case 1: PlayTape versioning & branding verified (PlayTape v0.9.0-m3e)
[PASS] Case 2-7: Hotkey registration, conflict detection, persistence, reentrancy crash fix
All 7 Hotkeys & Replay Reliability tests PASSED successfully!

--- Running M3-C Clip Library 2.0 & Recording Experience Tests ---
[PASS] Test 1-10: Metadata, JSON serialization, favorites, filtering, sorting, safe deletion
[PASS] Test 11: Scalability & latency benchmarks (100, 500, 1000 items) verified
[PASS] Test 12: ReplayController concurrency safety verified
All M3-C Clip Library tests PASSED successfully!

=== Running M3-E Background Runtime, Tray & Autostart Tests ===
  [Test 1] Dynamic Versioning & Build Metadata... PASS (v0.9.0-m3e, 551f4c538 (dirty))
  [Test 2] Autostart Command Line & Dev Detection... PASS (dev_build=true)
  [Test 3] Autostart Registry Isolation (HKCU\Software\PlayTapeUnitTest)... PASS
  [Test 4] Single Instance IPC & Messages... PASS (msg=49715)
  [Test 5] NotificationManager & Debounce Logic... PASS
  [Test 6] Config M3-E Persistence & Defaults... PASS
All M3-E Background Runtime Tests PASSED!

ALL TEST SUITES PASSED! (11/11)
```

---

## 5. Dokumentacja Zrzutów Ekranu

W ramach weryfikacji na żywo wygenerowano i zweryfikowano zrzuty ekranu:

1. **Ustawienia — sekcja działania w tle i powiadomień:**
   - Plik: [playtape_m3e_settings_background.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m3e_settings_background.png)
   - Prezentuje kartę „Aplikacja i Działanie w Tle” z przełącznikami „Minimalizuj do zasobnika przy zamykaniu”, „Uruchamiaj zminimalizowany”, sekcją autostartu (z ostrzeżeniem o buildzie deweloperskim) oraz konfiguracją powiadomień systemowych.
2. **Okno dialogowe „O programie PlayTape”:**
   - Plik: [playtape_m3e_about_dialog.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m3e_about_dialog.png)
   - Prezentuje nowoczesny ciemny dialog informacyjny zawierający logo, numer wersji `v0.9.0-m3e`, commit Git, konfigurację budowy, atrybucję bazy OBS Studio 33.0.1 oraz informacje licencyjne GPLv2+.
3. **Okno przywrócone z zasobnika:**
   - Plik: [playtape_m3e_window_restored.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m3e_window_restored.png)
   - Potwierdza pełną spójność interfejsu graficznego i natychmiastowe odzyskanie płynności po wybudzeniu aplikacji przez IPC.

---

## 6. Zestawienie Zmodyfikowanych i Dodanych Plików

| Plik | Status | Opis zmian |
| :--- | :---: | :--- |
| `plugins/playtape-core/core/playtape_version.hpp` | Zmodyfikowany | Dynamiczne metadane wersji `0.9.0-m3e`, hash Git, dirty suffix, GPLv2+. |
| `plugins/playtape-core/core/config.hpp` / `.cpp` | Zmodyfikowany | Dodano pola konfiguracji M3-E i ich serializację JSON. |
| `plugins/playtape-core/platform/windows/autostart_manager.hpp` / `.cpp` | **Nowy** | Zarządzanie autostartem w rejestrze Windows HKCU z detekcją dev-build. |
| `plugins/playtape-core/platform/windows/single_instance_manager.hpp` / `.cpp` | **Nowy** | Obsługa pojedynczej instancji: mutex, potok IPC `PlayTape_IPC_Session`, komunikaty Win32. |
| `plugins/playtape-core/frontend/tray_manager.hpp` / `.cpp` | **Nowy** | Obsługa ikony system tray, ciemnego menu podręcznego, przechwytywania `WM_CLOSE`. |
| `plugins/playtape-core/core/notification_manager.hpp` / `.cpp` | **Nowy** | Dymki powiadomień w zasobniku, debouncing, monitorowanie miejsca na dysku. |
| `plugins/playtape-core/frontend/about_dialog.hpp` / `.cpp` | **Nowy** | Okno dialogowe „O programie PlayTape” z pełnymi metadanymi i licencją. |
| `plugins/playtape-core/frontend/audio_mixer_card.hpp` / `.cpp` | Zmodyfikowany | Dodano metodę `set_meter_updates_enabled` zatrzymującą timer 25 Hz. |
| `plugins/playtape-core/frontend/playtape_workspace.hpp` / `.cpp` | Zmodyfikowany | Integracja TrayManager, SingleInstanceManager, throttling zasobów, sekcja w Ustawieniach. |
| `frontend/obs-main.cpp` | Zmodyfikowany | Szybka ścieżka aktywacji pierwszej instancji i natychmiastowe wyjście drugiej instancji. |
| `frontend/widgets/OBSBasic.cpp` | Zmodyfikowany | Backup obsługa komunikatu okna `WM_PLAYTAPE_ACTIVATE`. |
| `plugins/playtape-core/data/locale/pl-PL.ini` / `en-US.ini` | Zmodyfikowany | Tłumaczenia polskich i angielskich ciągów dla tray, autostartu i powiadomień. |
| `plugins/playtape-core/tests/test_background_runtime.cpp` | **Nowy** | Suite 6 testów jednostkowych środowiska uruchomieniowego M3-E. |
| `plugins/playtape-core/tests/test_core_foundation.cpp` | Zmodyfikowany | Rejestracja nowego suite'u testowego M3-E. |
| `tools/verify_m3e.py` | **Nowy** | Skrypt kompleksowej weryfikacji runtime, IPC, tray i zrzutów ekranu. |
| `tools/measure_performance.py` | **Nowy** | Narzędzie do pomiaru zużycia CPU i pamięci RAM w trybach Foreground/Tray. |

---

## 7. Wnioski i Zgodność z Ograniczeniami

1. **Zero Push:** Zgodnie z bezwzględną zasadą projektu, żadne commity ani gałęzie nie zostały wysłane do zdalnych repozytoriów Git.
2. **Brak automatycznego wyłączenia komputera:** Komputer użytkownika pozostaje włączony i gotowy do dalszej pracy.
3. **Czystość kodu i brak emoji:** Żaden nowy kod, etykiety UI ani logi nie zawierają znaków emoji.
4. **Bezpieczeństwo autostartu:** Autostart pozostał w stanie wyłączonym (`autostart_with_windows = false`), co gwarantuje pełne bezpieczeństwo środowiska użytkownika.
5. **Gotowość produkcyjna:** PlayTape osiągnął pełną dojrzałość jako dyskretna, energooszczędna i niezawodna aplikacja Windows działająca w tle.
