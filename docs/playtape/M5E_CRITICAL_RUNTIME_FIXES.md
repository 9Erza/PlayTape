# PlayTape M5-E — Critical Runtime Fixes: Startup, Studio Auto-Fit & Native Display Defaults

**Wersja bazowa:** `0.18.0-m5d` (commit `c977d7055419a9983f6a47998382154354fdf885`)  
**Wersja docelowa:** `0.18.1-m5e`  
**Wersja PE / instalatora:** `0.18.1.0` / `0.18.1`  
**Data wdrożenia:** 14 listopada 2026 r.  
**Status jakościowy:** 100% testów jednostkowych zaliczonych, zweryfikowana paczka Portable i instalator Inno Setup.

---

## 1. Wstęp i cel etapu M5-E

Etap M5-E został zrealizowany w odpowiedzi na bezpośrednie testy rzeczywistego użytkownika na maszynie z systemem Windows 11 podczas rozgrywki w Counter-Strike 2. Wykryto w nich realne uciążliwości użytkowe, które obniżały komfort codziennego korzystania z PlayTape:
1. Pojawianie się blokującego okna modalnego Safe Mode („Program PlayTape nie został poprawnie wyłączony. Czy uruchomić w trybie awaryjnym?”) przy normalnym uruchamianiu aplikacji.
2. Niewłaściwe domyślne skalowanie podglądu Studio (stały zoom ~32% zamiast automatycznego dopasowania do okna).
3. Obcinanie obrazu z gry 1440p na płótnie kompozycji zamiast automatycznego przeskalowania i wycentrowania.
4. Niedziałające przyciski transformacji na płótnie Studio (*Dopasuj*, *Wyśrodkuj*, *Rozciągnij*, *Resetuj*).
5. Wybór nieoptymalnego monitora i rozdzielczości jako domyślnych wartości profilu nagrywania.
6. Mylące komunikaty interfejsu (m.in. fałszywa obietnica bezstratności w CQP 22, nieaktualny stan bufora powtórek).

Wszystkie powyższe problemy zostały naprawione u źródła w kodzie C++20 / Qt6 / libobs.

---

## 2. Zrealizowane zadania i naprawy

### 2.1. P0-1: Całkowite usunięcie blokującego dialogu Safe Mode z normalnego startu

* **Przyczyna źródłowa:**
  1. Klasyczny OBS sprawdzał plik wartowniczy (`sentinel`) poprzez `OBSApp::checkForUncleanShutdown()` i wyświetlał modalne okno dialogowe z pytaniem o tryb awaryjny.
  2. W PlayTape przy zamykaniu aplikacji z zasobnika systemowego (`TrayManager::request_exit()`), zbyt krótki timer (150 ms) wywoływał `qApp->quit()` przed zakończeniem procedury zamykania okna głównego i biblioteki libobs, w wyniku czego plik wartowniczy nie był usuwany z dysku i kolejny start aplikacji zawsze traktowany był jako „unclean shutdown”.
* **Rozwiązanie:**
  - W `frontend/OBSApp.cpp` zmodyfikowano `checkForUncleanShutdown()`: w normalnym trybie pracy PlayTape pomija wyświetlanie blokującego okna modalnego i uruchamia się bezpośrednio w docelowym interfejsie gamingowym. Zdarzenie jest odnotowywane w logach diagnostycznych (`info: [playtape] Unclean shutdown detected - launching regular PlayTape workspace`).
  - Dedykowana flaga wiersza poleceń `--safe-mode` nadal działa i umożliwia świadome wejście w tryb awaryjny.
  - W destruktorze `OBSApp::~OBSApp()` dodano jawne wywołanie `crashHandler_->applicationShutdownHandler()`, usuwające plik wartowniczy.
  - W `TrayManager::request_exit()` usunięto przedwczesny timer 150 ms na rzecz bezpiecznego watchdog fallbacku (8 s), pozwalając `closeEvent()` okna głównego na prawidłowe zwolnienie zasobów OBS.

### 2.2. P0-2: Studio Video Auto-Fit & Dynamic Scaling

* **A. Skalowanie podglądu Studio (Viewport Preview Auto Fit):**
  - W `frontend/widgets/OBSBasic_SceneCollections.cpp` wymuszono domyślne ustawienie `fixedScaling = false` przy ładowaniu kolekcji scen, eliminując stały zoom 32%.
  - W `PlayTapeWorkspace` zaimplementowano funkcję `setPreviewScalingWindow()`, która jest dynamicznie wywoływana przy przełączeniu na zakładkę Studio, przy przełączaniu podglądu oraz przy zdarzeniu `resizeEvent()`, gwarantując natychmiastowe dopasowanie obrazu do dostępnego obszaru okna bez pasków przewijania.
* **B. Automatyczne dopasowanie źródła gry (Game Source Auto Fit):**
  - W `CaptureStateManager` dodano buforowanie ostatnich wymiarów źródła (`last_scaled_w_`, `last_scaled_h_`) oraz flagi przechwytywania (`last_was_hooked_`).
  - W metodzie `tick()` w momencie nadejścia pierwszych poprawnych klatek z gry (lub zmiany rozdzielczości gry, np. 2560x1440 na płótnie 1920x1080 lub 1280x960 4:3 stretched), następuje automatyczne przeliczenie współczynnika skali `s = min(canvas_w / game_w, canvas_h / game_h)` oraz pozycji `pos = ((canvas - game*s)/2)` z zachowaniem proporcji (letterbox/pillarbox) i natychmiastowe zastosowanie do sceny.

### 2.3. P0-3: Przyciski transformacji Studio — bezpośrednia manipulacja `obs_sceneitem_t`

* **Przyczyna źródłowa:**
  - Wcześniejsza implementacja wysyłała zdarzenia do akcji `actionFitToScreen`, `actionCenterToScreen` itp. Akcje te w OBS działają na doku `ui->sources`, który w PlayTape nie był aktywny/zaznaczony, przez co kliknięcie nie wywoływało żadnego skutku.
* **Rozwiązanie:**
  - W `PlayTapeWorkspace` zaimplementowano funkcję `get_active_or_selected_scene_item()`, która pobiera aktywny element sceny gry (`game_capture`) lub zaznaczony element.
  - Przyciski transformacji (*Dopasuj do ekranu*, *Wyśrodkuj na ekranie*, *Rozciągnij do ekranu*, *Resetuj transformację*) pobierają wymiary płótna OBS (`obs_video_info`), wymiary źródła (`obs_source_get_width/height`), obliczają precyzyjny wektor skali i pozycji (`struct vec2`), ustawiają parametry bezpośrednio przez `obs_sceneitem_set_scale` i `obs_sceneitem_set_pos`, zapisują scenę za pomocą `obs_frontend_save()` oraz odświeżają karty właściwości i podgląd.
  - Zwiększono minimalną szerokość przycisków w UI (`setMinimumWidth(80)`), eliminując obcinanie etykiet tekstowych.

### 2.4. P0-4 & P0-5: Domyślny monitor główny oraz natywna rozdzielczość ekranu

* **Wykrywanie monitora głównego:**
  - W `RecordingProfileService` zaimplementowano funkcje Win32 API: `get_primary_display_index()` oraz `get_primary_display()`, analizujące flagę `MONITORINFOF_PRIMARY`.
* **Domyślne ustawienia profilu:**
  - W `get_recommended_settings()` domyślna rozdzielczość płótna i wyjścia jest automatycznie ustawiana na natywne wymiary monitora głównego (dla monitora 1440p: `2560x1440` przy 60 FPS z zalecanym CBR 24 000 kbps).
  - W `PlayTapeWorkspace` na liście monitorów wprowadzono opcję domyślną pod indeksem 0: *"Automatycznie — monitor główny (zalecane)"* o wartości `-1`.
  - W trybie automatycznym rozdzielczość bazowa i docelowa podążają za natywną rozdzielczością wybranego ekranu, natomiast ręczne modyfikacje użytkownika na liście rozdzielczości lub w panelu zaawansowanym są ściśle zachowywane.

### 2.5. P1: Usunięcie sprzecznych i nieaktualnych komunikatów

* Zastąpiono wprowadzający w błąd opis trybu CQP 22 („brak strat detali”) rzetelną informacją: *„Wysoka jakość wizualna (zalecana)”*.
* W etykiecie enkodera w panelu gier dodano precyzyjną informację o współczynniku skalowania, np. gdy źródło 2560x1440 jest skalowane do 1920x1080: `Skalowanie ze źródła 2560x1440: 0.75x`.
* Ukryto komunikat `m_studio_canvas_hint` (*„Podgląd pojawi się po wykryciu gry”*), gdy źródło jest aktywne lub generuje klatki.
* W sekcji statusu powtórki: gdy bufor jest zatrzymany, wyświetlany jest jasny stan *„Zatrzymany • Uruchom klawiszem F10”* zamiast mylącego opisu skrótu zapisu Alt+0.

---

## 3. Zestawienie zmodyfikowanych plików

| Ścieżka | Zakres modyfikacji |
|---|---|
| `frontend/OBSApp.cpp` | Usunięcie modalnego dialogu Safe Mode przy standardowym starcie, czyszczenie pliku wartowniczego |
| `frontend/cmake/windows/obs.rc.in` | Podbicie wersji PE do `0.18.1.0`, ProductVersion `0.18.1-m5e` |
| `frontend/widgets/OBSBasic_SceneCollections.cpp` | Wymuszenie `fixedScaling = false` (Window Auto-Fit) jako domyślnej skali podglądu |
| `installer/playtape_setup.iss` | Podbicie `MyAppVersion` do `0.18.1` |
| `plugins/playtape-core/CMakeLists.txt` | Podbicie `PLAYTAPE_VERSION_STRING` do `0.18.1-m5e` |
| `plugins/playtape-core/core/capture_state_manager.hpp/.cpp` | Dynamiczne automatyczne dopasowanie transformacji źródła gry po nadejściu klatek |
| `plugins/playtape-core/core/playtape_version.hpp` | Podbicie fallback stringu do `0.18.1-m5e` |
| `plugins/playtape-core/core/recording_profile.hpp/.cpp` | Detekcja monitora głównego Win32 (`MONITORINFOF_PRIMARY`), natywna rozdzielczość ekranu |
| `plugins/playtape-core/frontend/playtape_workspace.hpp/.cpp` | Opcja monitora głównego w UI, bezpośrednie sterowanie transformacją sceny, auto-fit podglądu Studio, spójne komunikaty stanu |
| `plugins/playtape-core/frontend/tray_manager.cpp` | Usunięcie przedwczesnego `qApp->quit()`, czysty shutdown zapobiegający błędnemu sentinelowi |
| `plugins/playtape-core/tests/test_background_runtime.cpp` | Asercja wersji `0.18.1-m5e` |
| `plugins/playtape-core/tests/test_hotkeys_and_reliability.cpp` | Asercja wersji `0.18.1-m5e` |
| `plugins/playtape-core/tests/test_recording_profiles.cpp` | Test jednostkowy monitora głównego, natywnej rozdzielczości i matematyki transformacji M5-E |
| `scripts/build-installer.ps1` | Domyślna wersja `0.18.1` |
| `scripts/package-portable.ps1` | Domyślna wersja `0.18.1` |
| `scripts/package-symbols.ps1` | Domyślna wersja `0.18.1` |
| `scripts/verify-package.ps1` | Domyślna wersja `0.18.1` |

---

## 4. Wyniki weryfikacji i testów

1. **Testy jednostkowe (`test-playtape-core.exe`):**
   - 15 zestawów testowych (Foundation, Game Discovery, Replay Controller 20 Cases, Defaults, Profiles, Capture State, Audio Manager, Clip Editor, Hotkeys, Clip Library, Background Runtime, Diagnostics & Updates, Smart Clips & Events, Recording Profiles M4-E/M5-E).
   - **Wynik:** 100% PASS (0 błędów, 0 ostrzeżeń).
2. **Weryfikacja pakietu dystrybucyjnego (`verify-package.ps1`):**
   - Wypakowanie i analiza Portable ZIP: `[PASS]`.
   - Cicha instalacja testowa instalatora Inno Setup: `[PASS]`.
   - Weryfikacja metadanych PE `PlayTape.exe` (`0.18.1.0` / `0.18.1-m5e`): `[PASS]`.
   - Brak symboli `.pdb` w paczkach wydaniowych: `[PASS]`.
   - Cicha deinstalacja i nienaruszalność folderu użytkownika `C:\Users\erykz\Videos\PlayTape`: `[PASS]`.
3. **Sumy kontrolne wydań (SHA-256):**
   - `PlayTape-0.18.1-win-x64-portable.zip`: `14bebeaa754d021722649e3481a69e6320659a20e96c735ef93d893dd2bfd3ba` (210.36 MB)
   - `PlayTape-Setup-0.18.1-win-x64.exe`: `0ab8de882db453555b3a8a38eb09763cdc0616a124f8077a21f85aa3847a98f7` (149.94 MB)
