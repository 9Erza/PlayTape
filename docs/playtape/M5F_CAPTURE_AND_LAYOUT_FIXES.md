# PLAYTAPE M5-F — PER-GAME CAPTURE PROFILES, 4:3 STRETCHED FIX & RESPONSIVE GAME UI

**Wersja bazowa:** `0.18.1-m5e` (commit `fae2af100`)  
**Wersja docelowa:** `0.18.2-m5f`  
**Wersja PE / instalatora:** `0.18.2.0` / `0.18.2`  
**Status:** Zrealizowano pomyślnie, 100% testów PASS, dystrybucja zweryfikowana  

---

## 1. PODSUMOWANIE WYKONAWCZE

Etap **M5-F** był bezpośrednią odpowiedzią na wyniki testów przeprowadzonych przez użytkownika w grze Counter-Strike 2. Zidentyfikowano i wyeliminowano następujące problemy źródłowe:

1. **Czarny pasy w trybie 4:3 (np. 1920×1440 lub 1280×960 na płótnie 16:9):**  
   - Wcześniejszy kod skalowania w `apply_aspect_ratio_transform` zawsze wyliczał proporcjonalne dopasowanie (`Fit`) z użyciem `std::min(sx, sy)`, co na płótnie 2560×1440 dla źródła 1920×1440 dawało skalę `(1.0, 1.0)` i symetryczne czarne pasy po 320 px po bokach.
   - Przyciski transformacji w Studio modyfikowały jedynie obiekt `obs_sceneitem_t` w bieżącej scenie, nie zapisując wybranego trybu do profilu gry ani do `CaptureStateManager`. W efekcie kolejny cykl `tick()` natychmiast przywracał domyślny tryb `Fit`.

2. **Różnice między Window Capture a Game Capture:**  
   - Przechwytywanie okna (WGC) pobiera klatki z menedżera okien pulpitu (DWM). W przypadku gier uruchomionych w trybie pełnoekranowym lub bez ramek w proporcjach 4:3 na monitorze 16:9, bufor okna pulpitu często zawiera pasy wygenerowane przez sterownik/DWM bezpośrednio w samej teksturze.
   - Przechwytywanie gry (Game Capture) podłącza się pod swapchain DXGI bezpośrednio wewnątrz procesu `cs2.exe`, pobierając czysty bufor renderowania 1920×1440 bez pasów.
   - Rozwiązanie: CS2 domyślnie korzysta z Game Capture w trybie `Stretch`. Ponadto wprowadzono inteligentny fallback z Game Capture na Window Capture po 10 nieudanych cyklach hookowania (~5 sekund) — wyłącznie wtedy, gdy użytkownik nie wymusił ręcznie trybu i gdy bufor powtórek nie zapisuje akurat klipu.

3. **Rozjeżdżający się układ zakładki Gry po wykryciu procesu gry:**  
   - Karta aktywnej gry (`m_game_active_card`) posiadała etykiety bez zawijania tekstu (`setWordWrap(true)`), co przy długich ścieżkach procesów (np. `steamapps\common\...`) rozciągało cały kontener do ponad 1000 px.
   - Przyciski i listy rozwijane były ułożone w jednym, nierozwijalnym wierszu.
   - `QScrollArea` nie blokował poziomego paska przewijania, przez co prawa karta ("Ostatnio Zapisana Powtórka") była ucinana i wypychana poza ekran.

4. **Duplikacja przycisków i brak reaktywności Studio:**  
   - W prawym panelu Studio występował zduplikowany przycisk "Zmień nazwę" (jeden pod listą źródeł, drugi w wierszu zarządzania). Został on usunięty.
   - Podgląd sceny w Studio został powiązany z ruchem splittera (`m_studio_splitter->splitterMoved`) oraz zdarzeniem zmiany rozmiaru okna, gwarantując dynamiczny auto-fit bez obcinania ramek.

---

## 2. SZCZEGÓŁOWY AUDYT PRZYCZYN ŹRÓDŁOWYCH

| Obszar | Przyczyna źródłowa | Zastosowana naprawa produkcyjna |
|---|---|---|
| **4:3 Stretched Fix** | Tryb `Stretch` nie był w pełni zaimplementowany w pętli automatycznego dopasowywania; brakowało niezależnego skalowania osi X i Y (`canvas_w / src_w`, `canvas_h / src_h`). | Zaimplementowano w `CaptureStateManager::apply_aspect_ratio_transform` pełne niezależne skalowanie osi X/Y bez `min()`, z pozycją `(0, 0)` oraz zerowymi pasami. |
| **Persystencja trybu proporcji** | Zmiana proporcji w Studio lub w zakładce Gry nie była trwale przypisywana do profilu gry z flagą `manual_override`. | Wprowadzono 4 jawne tryby: `Fit (0)`, `Fill (1)`, `Stretch (2)`, `Manual (3)`. Zmiana w UI natychmiast zapisuje profil do JSON oraz synchronizuje `CaptureStateManager`. |
| **Profilowanie per-game** | Profile gier nie przechowywały preferowanej metody przechwytywania, ustawień kadrowania (`crop`) ani flagi nadpisania ręcznego. | Rozszerzono `GameProfile` o `active_capture_method`, `crop_left/top/right/bottom`, `auto_fit_mode`, `manual_override`. Domyślne profile: CS2 (`GameCapture`, `Stretch`), LoL Client (`WindowCapture`, `Fit`), LoL Match (`GameCapture`, `Fit`). |
| **Pillarbox w Window Capture** | WGC na borderless 4:3 zwraca ramkę z czarnymi pasami zaszytymi w teksturze. | Dodano wsparcie dla parametrów kadrowania `obs_sceneitem_set_crop` oraz domyślne preferowanie Game Capture dla gier 4:3 stretched. |
| **Przepełnienie układu w Gry** | Brak `setWordWrap(true)` na etykietach, brak ograniczeń szerokości wierszy i brak `ScrollBarAlwaysOff`. | Dodano `scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff)`, włączono `setWordWrap(true)` na wszystkich etykietach diagnostycznych i metadanych, podzielono kontrolki na responsywne wiersze. |
| **Duplikacja UI Studio** | Podwójna deklaracja i umieszczenie `m_source_rename_btn` w panelu bocznym Studio. | Usunięto nadmiarowy przycisk, zachowując spójny wiersz akcji: Zmień nazwę, Właściwości, Filtry, Usuń. |

---

## 3. ZMODYFIKOWANE PLIKI ŹRÓDŁOWE

1. `plugins/playtape-core/CMakeLists.txt` — podbicie wersji do `0.18.2-m5f`.
2. `plugins/playtape-core/core/playtape_version.hpp` — podbicie wersji fallback do `0.18.2-m5f`.
3. `frontend/cmake/windows/obs.rc.in` — wersja zasobów PE `0.18.2.0`, string `0.18.2-m5f`.
4. `installer/playtape_setup.iss` — wersja instalatora `0.18.2`.
5. `scripts/package-portable.ps1`, `build-installer.ps1`, `package-symbols.ps1`, `verify-package.ps1` — domyślna wersja `0.18.2`.
6. `plugins/playtape-core/core/game_profile.hpp`:
   - Dodano `AspectRatioMode::Manual = 3`.
   - Rozszerzono `GameProfile` o `active_capture_method`, `crop_left`, `crop_top`, `crop_right`, `crop_bottom`, `auto_fit_mode`, `manual_override`.
7. `plugins/playtape-core/core/game_profile_manager.hpp` & `.cpp`:
   - Zaktualizowano serializację i deserializację pól M5-F.
   - Wycofano migrację wymuszającą Window Capture dla CS2.
   - Zaimplementowano dedykowane profile domyślne dla CS2, League of Legends Client i Match.
   - Dodano `update_crop_settings` oraz obsługę `manual_override`.
8. `plugins/playtape-core/core/capture_state_manager.cpp`:
   - Zaimplementowano bezwzględny tryb `Stretch` (Scale X = canvas_w / src_w, Scale Y = canvas_h / src_h, Pos = (0, 0)).
   - Dodano obsługę kadrowania sceny (`obs_sceneitem_set_crop`).
   - W `tick()` uwzględniono `AspectRatioMode::Manual` i `auto_fit_mode`.
   - Zaimplementowano inteligentny fallback z Game Capture na Window Capture po 10 nieudanych cyklach przy braku `manual_override`.
9. `plugins/playtape-core/frontend/playtape_workspace.cpp`:
   - Usunięto zduplikowany przycisk "Zmień nazwę" w panelu bocznym Studio.
   - Wdrożono synchronizację przycisków transformacji (*Dopasuj*, *Wyśrodkuj*, *Rozciągnij*, *Resetuj*) z `CaptureStateManager` i `GameProfile`.
   - Dodano pozycję "Ręczny (Custom / Studio)" do listy wyboru proporcji w zakładce Gry.
   - Przebudowano układ zakładki Gry: `ScrollBarAlwaysOff`, `setWordWrap(true)`, responsywne 2-wierszowe kontrolki, bezpieczne skalowanie kart hardware i ostatniego klipu.
   - Podpięto zdarzenie przesunięcia splittera Studio pod procedurę auto-fit podglądu.
10. `plugins/playtape-core/tests/test_game_profiles.cpp` & `test_recording_profiles.cpp`:
    - Dodano testy per-game defaults (CS2 Stretched, LoL Client Window, LoL Game Hook).
    - Dodano testy persystencji kadrowania (crop) i manual override.
    - Dodano weryfikację matematyki rozciągania 4:3 (1920×1440 na 2560×1440, 1280×960 na 1920×1080).

---

## 4. WYNIKI TESTÓW I WERYFIKACJA

### Testy jednostkowe (`test-playtape-core.exe`)
Wszystkie 14 modułów testowych zakończyło się wynikiem **PASS (100%)**:
- Foundation, Game Discovery, Replay Controller (20 Cases), Defaults, Profiles (M2-B/M5-F), Capture State, Audio Manager, Clip Editor, Hotkeys & Reliability, Clip Library, Background Runtime (Tray/Autostart), Diagnostics & Updates, Smart Clips & Events (CS2 GSI / LoL API), Universal Recording Engine (36 Canonical CBR + Ultrawide + M5-F Stretch Math).

### Weryfikacja pakietów dystrybucyjnych (`verify-package.ps1`)
- **Archiwum Portable:** Rozpakowanie, weryfikacja sumy kontrolnej, brak symboli debugowania (*.pdb), obecność `portable_mode.txt` i FFmpeg CLI: `[PASS]`.
- **Instalator Windows:** Cicha instalacja, weryfikacja plików binarnych, czyste usunięcie przez deinstalator bez naruszania folderu nagrań użytkownika `C:\Users\erykz\Videos\PlayTape`: `[PASS]`.

---

## 5. SUMY KONTROLNE DYSTRYBUCJI (SHA-256)

```text
873d34bd42790ec73ae5903be2c8d1ee914864995ef7e75d52a4f2b6da8392b4  PlayTape-0.18.2-win-x64-portable.zip
d3a04b5f4de75af70978ce95e8db8a79d6c2f31075eb5dc388fbdc801bf15c30  PlayTape-Setup-0.18.2-win-x64.exe
256fc38f4fa5d15178fd1cbd2cd983633988016b14f77a3c6ec4a05f0a26b9d3  PlayTape-0.18.2-win-x64-symbols.zip
```
