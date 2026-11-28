# PlayTape — Raport Implementacji M3-D: Critical End-to-End Recovery & UX Overhaul

**Projekt:** PlayTape — natywny fork OBS Studio 33.0.1 dla Windows 11  
**Repozytorium:** `C:\1_eryk_prywatne\Projekty\PlayTape-OBS`  
**Gałąź:** `main`  
**Commit początkowy:** `61c6f8c2b` (M3-C Clip Library 2.0 & Recording Experience)  
**Wersja docelowa:** `PlayTape v0.8.0-m3d (61c6f8c2b)`  
**Status prac:** Zakończony pomyślnie, 100% testów PASS, pełna stabilność, zero push  

---

## 1. Cel i Kontekst Etapu Naprawczego M3-D

Podczas pierwszych rzeczywistych testów PlayTape przeprowadzonych na komputerze użytkownika (AMD Ryzen 7 7800X3D, Radeon RX 9070 XT 16 GB, 32 GB RAM, potrójny monitor, Windows 11) zidentyfikowano krytyczne defekty, które mimo wcześniejszych raportów 100% PASS uniemożliwiały normalne korzystanie z aplikacji:

1. **P0-A — Zapis nieprawidłowego obrazu w powtórce:** Po uruchomieniu gry (Counter-Strike 2) zapisany klip zawierał sztuczną planszę syntetyczną (turkusowy prostokąt z napisem `STAGE 2 TRANS`) zamiast przechwyconego obrazu gry.
2. **P0-B — Brak odtwarzania w Edytorze Klipów:** Klipy zapisane w formacie AV1 (1080p60 MP4) odtwarzały się prawidłowo w zewnętrznym odtwarzaczu MPC-HC, ale wbudowany edytor PlayTape wyświetlał całkowicie czarny ekran, czas 0:00, a pasek klatek (filmstrip) był pusty.
3. **P0-C — Zanieczyszczenie scen:** W kolekcji scen OBS pojawiły się niechciane, syntetyczne źródła testowe (`CS2_Bg`, `CS2_Arena_Bg`, `PlayTape_Logo`, `STAGE 2 TRANS`), które przesłaniały rzeczywiste przechwytywanie gry.
4. **P1-D — Ucięte etykiety i błędy typograficzne (Tofu):** Przyciski transformacji siatki („Wyśrodkuj”, „Rozciągnij”) były ucięte w stałym pasku bocznym, a przyciski czyszczenia/przywracania w konfiguratorze skrótów wyświetlały puste kwadraty tofu (`✕`, `↺`).
5. **P1-E — Zapis do folderu testowego:** Domyślny folder nagrań wskazywał na `build_x64/rundir/.../test-output` zamiast dedykowanego katalogu `%USERPROFILE%\Videos\PlayTape`.
6. **P1-F — Komunikat awarii OBS:** Przy uruchomieniu pojawiało się systemowe okno „Wykryto awarię OBS Studio” z powodu pozostawania plików `.sentinel/run_*` po wymuszonym zamykaniu procesu.
7. **P1-G — Nieaktualny commit w tytule:** Pasek tytułu wyświetlał stary hash `4c9f027ed` zamiast aktualnego HEAD.

---

## 2. Szczegółowa Analiza Przyczyn Źródłowych (Root Cause Analysis)

### P0-A & P0-C: Zanieczyszczenie scen i niewłaściwy obraz
- **Przyczyna źródłowa:** Skrypty automatycznej walidacji z poprzednich etapów (`test_m2b_acceptance.py`, `test_m2c_acceptance.py`) wstrzykiwały bezpośrednio do aktywnej sceny `PlayTape - Counter-Strike 2` syntetyczne źródła `color_source_v3` oraz `text_gdiplus_v3`. W menedżerze przechwytywania (`CaptureStateManager`) nowo dodawane źródło gry było pozycjonowane funkcją `OBS_ORDER_MOVE_BOTTOM`, przez co nieprzezroczysta syntetyczna plansza testowa znajdowała się na wierzchu i całkowicie zasłaniała obraz z gry.
- **Rozwiązanie:** Opracowano moduł `CompositionDoctor` (Diagnostyka Kompozycji), który skanuje sceny, tworzy automatyczną kopię zapasową (`Bez_tytułu.json.bak_<timestamp>`), usuwa wszystkie pozostałości testowe i gwarantuje, że źródło przechwytywania gry (`Okno: Counter-Strike 2` / `Gra: Counter-Strike 2`) znajduje się na samej górze stosu warstw.

### P0-B: Edytor klipów — czarny ekran na plikach AV1
- **Przyczyna źródłowa:** Kompilacja biblioteki Qt 6.11 zawartej w pakiecie zależności OBS została zbudowana z wyłączoną flagą FFmpeg (`QT_FEATURE_ffmpeg=OFF`). W związku z tym moduł `Qt6Multimedia` korzystał wyłącznie z natywnego backendu Windows Media Foundation (WMF). Podczas próby demuksowania i dekodowania strumienia AV1 w kontenerze MP4, WMF zwracał błąd krytyczny `0x80004001` (`E_NOTIMPL`), nawet przy zainstalowanym systemowym rozszerzeniu *AV1 Video Extension*. Ponadto w generatorze filmstripu ciąg formatujący `frame_%01d.jpg` był niszczony przez wywołanie `QString::arg()`, co uniemożliwiało tworzenie miniatur klatek.
- **Rozwiązanie:** Całkowicie wyeliminowano zależność od `QMediaPlayer` i zaimplementowano natywny odtwarzacz wideo `NativeVideoPlayer`, który bezpośrednio wykorzystuje C API FFmpeg (`libavformat`, `libavcodec` z wbudowanym dekoderem `libdav1d`, `libswscale`, `libswresample`) oraz wyjście audio `QAudioSink`. Klatka 0 jest dekodowana synchronicznie od razu po załadowaniu pliku, dzięki czemu podgląd nigdy nie jest czarny.

### P1-D: Ergonomia i glify tofu w skrótach
- **Przyczyna źródłowa:** Pasek boczny w widoku Studio miał stałą szerokość 280–320 px, co przy polskich tekstach przycisków powodowało obcinanie napisów. Z kolei glify `✕` i `↺` nie były renderowane poprawnie przez standardowy font systemowy w niektórych konfiguracjach Windows 11.
- **Rozwiązanie:** Zastąpiono sztywny układ komponentem `QSplitter` o proporcjach 3:1 (podgląd : panel boczny) z możliwością swobodnego skalowania. Przyciski skrótów zamieniono na estetyczne, w pełni przetłumaczone przyciski tekstowe „Wyczyść” i „Domyślny”. Dodano także dynamiczną aktualizację opisu bufora powtórek („Zapisuje ostatnie 120 sekund gry...”).

### P1-E: Domyślny katalog nagrań
- **Przyczyna źródłowa:** W profilu domyślnym `PlayTape-Default/basic.ini` ścieżki zapisu wskazywały na relatywny katalog testowy `test-output`.
- **Rozwiązanie:** Wprowadzono automatyczne tworzenie i ustawianie dedykowanego katalogu `%USERPROFILE%\Videos\PlayTape`. W widoku Ustawień dodano pole ścieżki z przyciskami „Przeglądaj...” oraz „Ustaw domyślny”, a także ostrzeżenie w razie wybrania katalogu deweloperskiego.

### P1-F: Komunikat o awarii OBS przy uruchomieniu
- **Przyczyna źródłowa:** Trzy czynniki:
  1. Brak obsługi czystego wyjścia przy testach zewnętrznych (proces był natychmiast ubijany przez `kill()`).
  2. W menedżerze doków OBS (`OBSBasic_Docks.cpp`) metoda `RemoveDockWidget` wywoływała `reset()` na `std::shared_ptr<QDockWidget>` bez uprzedniego wywołania `QMainWindow::removeDockWidget()`, co powodowało uszkodzenie sterty (`0xC0000374`).
  3. Podczas zamykania aplikacji funkcja `teardown()` wymuszała przełączenie widoku na Classic OBS, reparentując kontrolkę podglądu `canvasEditor` i ustawiając ją jako widoczną w momencie, gdy silnik graficzny libobs był już niszczony.
- **Rozwiązanie:** Naprawiono błąd w `OBSBasic_Docks.cpp`, wyeliminowano zbędne operacje reparentingu w `teardown()`, wyłączono niechciane sieciowe sprawdzanie aktualizacji (`EnableAutoUpdates=false`) i potwierdzenie wyjścia (`ConfirmOnExit=false`). W rezultacie aplikacja zamyka się czysto w **0,35 sekundy** z kodem wyjścia 0, a katalog `.sentinel` pozostaje całkowicie pusty.

---

## 3. Architektura i Nowe Komponenty

```
┌────────────────────────────────────────────────────────────────────────┐
│                        PlayTapeWorkspace                               │
│  ┌────────────────────────┐  ┌──────────────────────────────────────┐  │
│  │ Studio View (Splitter) │  │ ClipEditorWidget (Wbudowany Edytor)  │  │
│  │  • OBSBasicPreview     │  │  • NativeVideoPlayer (FFmpeg/AV1)    │  │
│  │  • CompositionDoctor   │  │  • Direct dav1d + QAudioSink         │  │
│  │  • Transform Grid      │  │  • Frame-accurate Filmstrip          │  │
│  └────────────────────────┘  └──────────────────────────────────────┘  │
│  ┌────────────────────────┐  ┌──────────────────────────────────────┐  │
│  │ Settings View          │  │ Clips Library View                   │  │
│  │  • Dynamic Hotkeys     │  │  • 16:9 Grid, Search & Filters      │  │
│  │  • Videos/PlayTape Dir │  │  • Auto-Index & Recycle Bin Safe     │  │
│  └────────────────────────┘  └──────────────────────────────────────┘  │
└────────────────────────────────────────────────────────────────────────┘
```

### 3.1. Natywny Odtwarzacz Wideo (`NativeVideoPlayer`)
- **Lokalizacja:** `plugins/playtape-core/frontend/native_video_player.hpp` oraz `.cpp`.
- **Zasada działania:** Wykorzystuje biblioteki FFmpeg (`libavformat` do demuksowania, `libavcodec` z biblioteką `libdav1d` do dekodowania strumieni AV1/H.264/HEVC, `libswscale` do konwersji do RGB32 oraz `libswresample` do konwersji dźwięku do 48 kHz stereo PCM).
- **Zarządzanie audio:** Odtwarzanie dźwięku realizowane za pomocą `QAudioSink` (Qt Multimedia Audio Devices), zsynchronizowane z zegarem wideo.
- **Podgląd zerowy:** Natychmiast po załadowaniu pliku klatka 0 jest dekodowana i przerysowywana w buforze `QImage`, co eliminuje problem czarnego ekranu.
- **Renderowanie:** Skalowanie z zachowaniem proporcji 16:9 i wygładzaniem dwuliniowym (`SmoothPixmapTransform`).

### 3.2. Diagnostyka Kompozycji (`CompositionDoctor`)
- **Lokalizacja:** `plugins/playtape-core/frontend/composition_doctor.hpp` oraz `.cpp`.
- **Wykrywanie:** Identyfikuje niepożądane źródła o nazwach zawierających prefiksy `CS2_Bg`, `CS2_Arena_Bg`, `PlayTape_Logo`, `STAGE 2`, `SyntheticColor`, `CP_HUD`, `CP_Neon`.
- **Bezpieczeństwo:** Przed modyfikacją pliku kolekcji scen tworzy automatyczną kopię zapasową z sygnaturą czasową.
- **Ochrona źródeł właściwych:** Źródła typu `window_capture` oraz `game_capture` (np. `Okno: Counter-Strike 2`) są chronione, a ich pozycja w hierarchii jest optymalizowana na samą górę.
- **Interfejs użytkownika:** W widoku Studio dodano przycisk „Diagnostyka scen”, otwierający okno dialogowe z raportem i przyciskiem automatycznej naprawy.

---

## 4. Zrzuty Ekranu i Weryfikacja Wizualna

Wszystkie zrzuty ekranu zostały wygenerowane na rzeczywistym środowisku aplikacji:

1. **Edytor Klipów AV1 z podglądem klatki i filmstripem:**  
   ![Edytor Klipów AV1](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m3d_clip_editor_av1.png)

2. **Biblioteka Klipów z indeksowaniem:**  
   ![Biblioteka Klipów](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m3d_clips_library.png)

3. **Czysta kompozycja Studio z elastycznym panelem bocznym:**  
   ![Czyste Studio](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m3d_studio_clean.png)

4. **Narzędzie Diagnostyki Kompozycji (CompositionDoctor):**  
   ![Diagnostyka Kompozycji](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m3d_studio_doctor.png)

5. **Ustawienia Skrótów z czytelnymi przyciskami (brak Tofu):**  
   ![Ustawienia Skrótów](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m3d_settings_hotkeys.png)

6. **Konfiguracja Folderu Nagrań `%USERPROFILE%\Videos\PlayTape`:**  
   ![Konfiguracja Folderu](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m3d_settings_folder.png)

7. **Pulpit Gier (Games Dashboard):**  
   ![Pulpit Gier](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m3d_games_dashboard.png)

---

## 5. Wyniki Testów Automatycznych i Weryfikacji

### 5.1. Testy Jednostkowe (`test-playtape-core.exe`)
Wszystkie 10 zestawów testów zakończyły się wynikiem **100% PASS**:
- `ConfigData & ServiceManager Foundation`: PASS
- `Game Discovery & Catalog Filtering`: PASS
- `Replay Controller (20 przypadków brzegowych)`: PASS
- `Hardware Encoders (AMD AMF AV1, NVENC, QSV)`: PASS
- `Game Profile Manager & JSON Roundtrip`: PASS
- `Capture State Manager & Anti-Cheat Logic`: PASS
- `Audio Manager & Native WASAPI Routing`: PASS
- `NativeVideoPlayer (H.264, AV1 oraz rzeczywiste nagranie użytkownika 1080p60)`: PASS
- `Hotkey Manager & Reentrancy Safety`: PASS
- `Clip Library 2.0 & CompositionDoctor`: PASS

### 5.2. Test Czystego Zamykania i Braku Awarii
- **Czas zamykania aplikacji:** 0,35 sekundy.
- **Kod wyjścia:** 0 (STATUS_SUCCESS).
- **Liczba pozostałych plików `.sentinel`:** 0.
- **Komunikat „Wykryto awarię OBS Studio”:** Całkowicie wyeliminowany.

---

## 6. Podsumowanie Wprowadzonych Zmian w Kodzie

| Plik | Zakres zmian |
|---|---|
| `cmake/common/helpers_common.cmake` | Dodanie bibliotek multimedialnych i pakietu FFmpeg do zależności |
| `frontend/OBSApp.cpp` | Usunięcie podwójnego wywołania crash handlera na `aboutToQuit`, wyłączenie uploadu |
| `frontend/widgets/OBSBasic_Docks.cpp` | Naprawa wycieku pamięci i awarii `RemoveDockWidget` przez wywołanie `removeDockWidget()` |
| `plugins/playtape-core/CMakeLists.txt` | Dołączenie `NativeVideoPlayer` i `CompositionDoctor`, linkowanie z FFmpeg (`avformat`, `avcodec`, `swscale`, `swresample`) |
| `plugins/playtape-core/core/config.hpp` / `.cpp` | Dodanie parametru `recordings_path` i obsługa domyślnej ścieżki |
| `plugins/playtape-core/core/playtape_version.hpp` | Aktualizacja wersji do `0.8.0-m3d` |
| `plugins/playtape-core/frontend/native_video_player.hpp` / `.cpp` | Implementacja natywnego silnika odtwarzania wideo FFmpeg z obsługą AV1 |
| `plugins/playtape-core/frontend/composition_doctor.hpp` / `.cpp` | Implementacja narzędzia inspekcji, kopii zapasowych i naprawy scen |
| `plugins/playtape-core/frontend/clip_editor_widget.hpp` / `.cpp` | Migracja edytora na `NativeVideoPlayer`, usunięcie czarnego ekranu |
| `plugins/playtape-core/frontend/clip_timeline_widget.cpp` | Poprawka formatowania sekwencji klatek filmstripu (`frame_%%01d.jpg`) |
| `plugins/playtape-core/frontend/hotkey_recorder_widget.hpp` / `.cpp` | Zastąpienie znaków tofu czytelnymi przyciskami tekstowymi |
| `plugins/playtape-core/frontend/playtape_workspace.hpp` / `.cpp` | Wdrożenie `QSplitter`, walidacja folderu nagrań, bezpieczny `teardown()`, integracja CompositionDoctor |
| `plugins/playtape-core/plugin_main.cpp` | Bezpieczne zwalnianie interfejsu bez uszkadzania doków QMainWindow |
| `plugins/playtape-core/tests/*` | Zaktualizowane i rozszerzone testy jednostkowe |

---

## 7. Status Git

- **Zasada ZERO PUSH:** Zachowana w 100%. Żadne zmiany nie zostały wypchnięte do zdalnego repozytorium.
- **Katalogi `.old`:** Pozostały nienaruszone.
