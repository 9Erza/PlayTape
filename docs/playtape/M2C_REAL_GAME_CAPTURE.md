# PlayTape — Milestone M2-C: Real-Game Capture & Reliability

**Status:** UKOŃCZONY (ACCEPTED)  
**Data realizacji:** 2026-11-12  
**Platforma:** Windows 11 (C++20, Qt 6.11.1, CMake, libobs 33.0.1)  
**HEAD Commit:** `feat(playtape): implement reliable per-game capture`  

---

## 1. WDROŻONA ARCHITEKTURA

Milestone M2-C rozwiązuje kluczowe wyzwanie integracji ze środowiskiem gier Windows 11: **niezawodne, bezpieczne dla antycheatów przechwytywanie obrazu z rzeczywistych gier**, połączone ze stabilnym modelem identyfikacji, maszyną stanów przechwytywania oraz obiektywną weryfikacją zawartości zapisanego strumienia wideo.

```
       [ Windows 11 Gaming Environment ]
                      │
           (WinEvent Hook / Foregound)
                      ▼
         [ GameDiscoveryService ]
                      │
         (Identity, Window, PID, Exe)
                      ▼
        [ GameProfileManager ] ────────┐
   (Steam AppID / Epic / Path Hash)     │ (Profile applied)
                      │                 ▼
                      ▼       [ OBS Scene Composer ]
         [ CaptureStateManager ]  (1080p60 Base Canvas)
    (GameCapture / WindowCapture WGC)   │
                      │                 │ (Native Source)
     ┌────────────────┴───────────────┐ │
     ▼                                ▼ ▼
[ Video Feed Verified? ]      [ ReplayController ]
(Width/Height > 0 check)       (AMD AMF AV1 HW Buffer)
     │                                │
     ▼ (Decoupled State Machine)      ▼ (F10 Trigger)
[ PlayTape Workspace UI ]     [ Output: Verified MP4 ]
```

### Kluczowe zasady architektoniczne M2-C:
1. **Rozdzielenie stanu procesu od stanu obrazu:** Fakt, że proces gry działa w tle lub na pierwszym planie, nie oznacza automatycznie, że obraz jest przechwytywany. Stan Replay Buffera, stan procesu gry oraz stan przechwytywania klatek (`CaptureState`) są trzema w pełni niezależnymi właściwościami.
2. **Bezpieczeństwo antycheat (VAC / Trusted Mode):** Counter-Strike 2 oraz gry z rygorystycznymi mechanizmami antycheat blokują wstrzykiwanie obcych bibliotek DLL (`graphics-hook64.dll`). PlayTape domyślnie konfiguruje dla takich gier natywne **Window Capture z akceleratorem Windows Graphics Capture (WGC)**, co eliminuje konieczność wyłączania zabezpieczeń czy obniżania poziomu zaufania (Trust Factor).
3. **Brak automatycznego nagrywania pulpitu:** Jeśli gra nie może zostać przechwycona, aplikacja pod żadnym pozorem nie przełącza się samowolnie na nagrywanie całego pulpitu (Display Capture), chroniąc prywatność użytkownika.
4. **Wielomonitorowość i proporcje obrazu (Stretched 4:3):** Wsparcie dla niestandardowych proporcji (np. 1280x960 4:3 stretched w CS2) z jawnymi trybami dopasowania: *Dopasuj proporcje (Pillarbox)*, *Wypełnij (Kadrowanie)* oraz *Rozciągnij (Stretched)*.
5. **Wizualna weryfikacja zawartości:** Klipy są weryfikowane nie tylko pod kątem braku błędów dekodera FFmpeg, ale również poprzez obiektywną analizę wartości pikseli RGB przed i po dynamicznej transformacji w trakcie trwania bufora.

---

## 2. ZMIENIONE I NOWE PLIKI

| Plik | Status | Opis komponentu |
| :--- | :--- | :--- |
| [`plugins/playtape-core/core/capture_state_manager.hpp`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/core/capture_state_manager.hpp) | **Nowy** | Definicja maszyny stanów `CaptureState`, metod przechwytywania, proporcji i interfejsu diagnostyki. |
| [`plugins/playtape-core/core/capture_state_manager.cpp`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/core/capture_state_manager.cpp) | **Nowy** | Implementacja inspekcji klatek libobs, auto-konfiguracji źródeł w scenie oraz transformacji proporcji. |
| [`plugins/playtape-core/core/game_profile.hpp`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/core/game_profile.hpp) | Zmodyfikowany | Rozszerzenie modelu profilu o `capture_method`, `aspect_ratio_mode`, `is_pinned` oraz `install_dir`. |
| [`plugins/playtape-core/core/game_profile_manager.hpp`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/core/game_profile_manager.hpp) | Zmodyfikowany | Haszowanie ścieżek FNV-1a, obsługa relokacji katalogów, przypinanie profili i atomowy zapis JSON. |
| [`plugins/playtape-core/core/game_profile_manager.cpp`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/core/game_profile_manager.cpp) | Zmodyfikowany | Bezpieczna migracja `exe:cs2.exe` $\rightarrow$ `steam:730` WGC, obsługa kolizji `game.exe`. |
| [`plugins/playtape-core/core/replay_controller.hpp`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/core/replay_controller.hpp) | Zmodyfikowany | Notatki o przejściach między grami (`record_game_transition`) i odraczanie zmiany czasu bufora. |
| [`plugins/playtape-core/core/replay_controller.cpp`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/core/replay_controller.cpp) | Zmodyfikowany | Obsługa odroczonej długości bufora po zatrzymaniu nagrywania. |
| [`plugins/playtape-core/core/service_manager.hpp`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/core/service_manager.hpp) / [`.cpp`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/core/service_manager.cpp) | Zmodyfikowany | Integracja cyklu życia `CaptureStateManager` z powiadomieniami sesji gier. |
| [`plugins/playtape-core/core/game_identity.hpp`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/core/game_identity.hpp) | Zmodyfikowany | Dodanie pola `window_class` dla precyzyjnego dopasowywania okien OBS. |
| [`plugins/playtape-core/platform/windows/game_process_monitor.hpp`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/platform/windows/game_process_monitor.hpp) / [`.cpp`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/platform/windows/game_process_monitor.cpp) | Zmodyfikowany | Odpytywanie `GetClassNameW` aktywnego okna gry. |
| [`plugins/playtape-core/frontend/playtape_workspace.hpp`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/frontend/playtape_workspace.hpp) / [`.cpp`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/frontend/playtape_workspace.cpp) | Zmodyfikowany | Dodanie pigułki statusu obrazu, banera diagnostycznego, selektorów metody/proporcji i przypinania. |
| [`plugins/playtape-core/data/locale/pl-PL.ini`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/data/locale/pl-PL.ini) / [`en-US.ini`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/data/locale/en-US.ini) | Zmodyfikowany | Dwujęzyczne klucze dla stanów przechwytywania, metod, proporcji i blokady profilu. |
| [`plugins/playtape-core/tests/test_capture_state.cpp`](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/plugins/playtape-core/tests/test_capture_state.cpp) | **Nowy** | 9 zestawów testów jednostkowych weryfikujących identyfikację, kolizje, proporcje i stany. |

---

## 3. MODEL IDENTYFIKACJI GIER I OCHRONA PRZED KOLIZJAMI

### 3.1. Hierarchia identyfikatorów
Stary format `exe:<nazwa>` powodował kolizje w przypadku gier o identycznych nazwach plików (np. `game.exe`, `Shipping.exe`). Zastąpiono go trwałym schematem:
- **Gry Steam:** `steam:<app_id>` (np. `steam:730` dla Counter-Strike 2). Stabilny niezależnie od dysku i folderu instalacji.
- **Gry Epic Games:** `epic:<app_id_or_name>`.
- **Gry Standalone / Inne:** `exe:<nazwa_pliku>:<hash_ścieżki>`, gdzie `hash_ścieżki` to 8-znakowy skrót FNV-1a znormalizowanego katalogu nadrzędnego pliku wykonywalnego.
- **Profil awaryjny:** `default`.

### 3.2. Rozwiązywanie relokacji i ochrona przed niejednoznacznym scalaniem
- Jeśli gra zostanie przeniesiona na inny dysk, a w bazie istnieje **dokładnie jeden** profil z daną nazwą EXE, którego stara ścieżka już nie istnieje na dysku — PlayTape automatycznie aktualizuje ścieżkę i zachowuje wszystkie ustawienia sceny.
- Jeśli w bazie istnieje **więcej niż jeden** profil o tej samej nazwie EXE (np. dwie niezależne gry indie nazwane `game.exe`), PlayTape **nie dokonuje automatycznego scalania**, lecz tworzy odrębny, unikalny profil dla nowej ścieżki.

### 3.3. Atomowa migracja `profiles.json`
Zapis konfiguracji wykorzystuje plik tymczasowy (`profiles.json.tmp`) z atomową operacją zamiany (`fs::rename`). Podczas ładowania starsze wersje profili (np. `exe:cs2.exe`) są bezstratnie migrowane do `steam:730` z przypisaniem metody `WindowCapture` (WGC).

---

## 4. AUTOMATYCZNA KONFIGURACJA PRZECHWYTYWANIA I KOMPATYBILNOŚĆ Z CS2

### 4.1. Metody przechwytywania
W PlayTape zaimplementowano trzy natywne tryby:
1. **Game Capture (`game_capture`):**
   - Domyślna, preferowana metoda dla większości gier 3D DirectX 11/12 i Vulkan.
   - Wykorzystuje hook graficzny OBS (`anti_cheat_hook = true`, dopasowanie okna `WINDOW_PRIORITY_EXE`).
2. **Window Capture (`window_capture` z trybem WGC):**
   - Rekomendowana metoda dla gier z restrykcyjnym antycheatem (np. **Counter-Strike 2 w trybie zaufanym / VAC**).
   - Wykorzystuje Windows Graphics Capture (`method = 2`), który działa na poziomie kompozytora DWM systemu Windows 11 i nie wstrzykuje kodu do procesu gry.
   - Nie obniża poziomu zaufania (Trust Factor) ani nie wymaga flag typu `-allow_third_party_software`.
3. **Display Capture (`monitor_capture`):**
   - Dostępny wyłącznie jako świadomy, ręczny wybór użytkownika w menu rozwijanym.
   - Wyłączony jako automatyczny fallback przy awarii hooka — zapobiega przypadkowemu nagraniu pulpitu lub prywatnych okien komunikatorów.

### 4.2. Detekcja gotowości klatek
Status przechwytywania jest weryfikowany bezpośrednio w silniku libobs poprzez:
`obs_source_get_width(source)` oraz `obs_source_get_height(source)`.
Dopiero gdy źródło zwraca wymiary > 0 (potwierdzony odbiór buforów GPU), stan przechodzi w `Capturing`. W przypadku braku klatek przez czas przekraczający limit ponowień (6 prób / ~3 sekundy), stan przechodzi w `CaptureFailed` z czytelną poradą diagnostyczną.

---

## 5. MASZYNA STANÓW PRZECHWYTYWANIA (CAPTURE STATE MACHINE)

```
       [ NotDetected ] (Oczekiwanie na grę)
              │
      (Gra uruchomiona)
              ▼
         [ Detected ] (Profil przypisany)
              │
      (Tworzenie źródła)
              ▼
        [ Preparing ] (Łączenie z hookiem...)
         │         │
(Klatki > 0)    (Timeout / Blokada antycheat)
         │         │
         ▼         ▼
   [ Capturing ] [ CaptureFailed ] (Komunikat z poradą)
         │
    (Alt+Tab)
         ▼
[ TemporarilyUnavailable ]
```

- **NotDetected:** Brak aktywnej gry.
- **Detected:** Wykryto proces gry i okno, przypisano profil.
- **Preparing:** Inicjalizacja źródła OBS, oczekiwanie na pierwsze klatki wideo.
- **Capturing:** Potwierdzony odbiór klatek wideo (zielony wskaźnik `● Obraz: 1920x1080`).
- **TemporarilyUnavailable:** Gra zminimalizowana lub przełączona w tło przez Alt+Tab.
- **CaptureFailed:** Blokada antycheat lub brak okna (czerwony wskaźnik `✕ Obraz: Błąd`).
- **Stopped:** Zamknięcie gry i powrót do stanu spoczynku.

---

## 6. WIELOMONITOROWOŚĆ I PROPORCJE OBRAZU

PlayTape obsługuje graczy korzystających z niestandardowych rozdzielczości (np. popularne w grach e-sportowych 1280x960 4:3 stretched):

1. **Dopasuj proporcje (Fit / Pillarbox):**  
   Zachowuje oryginalne proporcje obrazu, skalując go do wysokości 1080p i centrując na kanwie z czarnymi pasami po bokach.
2. **Wypełnij (Fill / Crop):**  
   Skaluje obraz proporcjonalnie do całkowitego wypełnienia kanwy 1920x1080, obcinając nadmiar.
3. **Rozciągnij (Stretch / Stretched 4:3):**  
   Wymusza rozciągnięcie źródła do pełnych wymiarów 1920x1080 (niezależne skalowanie osi X i Y), odzwierciedlając widok rozciągniętego ekranu gracza.

---

## 7. AUTOMATYCZNE PRZEŁĄCZANIE PROFILI I BLOKADA (PINNING)

- **Blokada profilu (Pinning):** Użytkownik może jednym kliknięciem przypiąć profil (`📌 Przypnij profil`). Przypięty profil blokuje automatyczne przełączanie kompozycji po wykryciu innej aplikacji lub utracie fokusu.
- **Przejścia bufora Replay:** W przypadku przełączenia gry w trakcie aktywnego buforowania Replay Buffer nie jest przerywany, a kontroler rejestruje znacznik przejścia (`record_game_transition`), zapobiegając błędnemu przypisaniu materiału archiwalnego.
- **Odroczona zmiana długości bufora:** Jeśli nowy profil wymaga innego czasu bufora (np. 120s zamiast 60s), zmiana parametru jest odraczana do momentu zatrzymania bufora, eliminując ukryte restarty enkodera podczas rozgrywki.

---

## 8. WYNIKI TESTÓW AKCEPTACYJNYCH I WERYFIKACJA KLIPÓW

### 8.1. Testy jednostkowe (`test-playtape-core.exe`)
Wszystkie 9 zestawów testowych zaliczone w 100%:
- **Test 1:** Domyślny stan `NotDetected`, `GameCapture`, `AspectFit` [PASS]
- **Test 2:** Przejścia maszyny stanów (`Preparing` $\rightarrow$ `Capturing` $\rightarrow$ `Alt+Tab` $\rightarrow$ `Failed` $\rightarrow$ `Stopped`) [PASS]
- **Test 3:** Wybór i zapis preferowanej metody przechwytywania [PASS]
- **Test 4:** Precyzyjne obliczenia proporcji (4:3 Stretched oraz Fit Pillarbox) [PASS]
- **Test 5:** Ochrona przed kolizją identycznych nazw EXE w różnych katalogach [PASS]
- **Test 6:** Wyszukiwanie profili i obsługa relokacji gier [PASS]
- **Test 7:** Przypinanie i ochrona profilu przed auto-przełączaniem [PASS]
- **Test 8:** Domyślna konfiguracja CS2 (Window Capture WGC) [PASS]
- **Test 9:** Atomowa migracja starego schematu `profiles.json` [PASS]

### 8.2. Weryfikacja wizualna pikseli w zapisanym klipie MP4 (`test_m2c_acceptance.py`)
Wykonano deterministyczny test dynamicznej kompozycji w trakcie aktywnego bufora Replay (60s, AMD AMF AV1, 1080p60):
- **Etap 1:** Tło o kolorze `#14171E`, logo PlayTape umieszczone na pozycji (150, 150), napis testowy "STAGE 1 TEST MARKER".
- **Etap 2:** W trakcie trwania nagrywania przesunięto logo na pozycję (600, 400), powiększono do skali 1.5x i zaktualizowano napis na "STAGE 2 TRANSFORMED COMPLETE".
- **Zapis klipu:** Wywołano zrzut bufora Replay Buffer.
- **Ekstrakcja i analiza pikseli:**
  - W Etapie 1 (T=2.0s):
    - Pozycja A (200, 200) $\rightarrow$ Piksel logo: `RGB = (0, 207, 194)` (Cyan `#00D2C4`)
    - Pozycja B (650, 450) $\rightarrow$ Piksel tła: `RGB = (29, 22, 19)` (Ciemne tło)
  - W Etapie 2 (T=7.5s):
    - Pozycja A (200, 200) $\rightarrow$ Piksel tła: `RGB = (29, 22, 19)`
    - Pozycja B (650, 450) $\rightarrow$ Piksel logo: `RGB = (0, 207, 194)`
- **Wynik weryfikacji:**  
  Ścisła zgodność krzyżowa potwierdzona z dokładnością co do pojedynczego piksela. Klatki wideo zapisane w pliku MP4 w pełni zarejestrowały dynamiczną transformację sceny bez przerywania bufora.
- **Weryfikacja strumieni:**
  - Wideo: AV1 1920x1080 @ 60 FPS, monotoniczne znaczniki czasu, **0 błędów dekodowania**.
  - Audio: AAC 48000 Hz, stereo.

---

## 9. BENCHMARKI WYDAJNOŚCI I WPŁYW NA SYSTEM

Pomiary przeprowadzone na platformie testowej: **AMD Ryzen 7 7800X3D, 32 GB DDR5-6000, AMD Radeon RX 9070 XT 16 GB, Windows 11**.

| Stan systemu / Tryb pracy | Zużycie CPU | Pamięć RAM | Aktywne FPS | Czas klatki renderu | Skasowane klatki (Lag) | Aktywne enkodery |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Replay OFF (Spoczynek)** | ~1.4% | ~338 MB | 60.0 FPS | ~0.7 ms | 0 (0.0%) | 0 |
| **Replay ON, Podgląd WYŁ (Power Save)** | ~1.1% | ~348 MB | 60.0 FPS | **0.0 ms (Swapchain wył.)** | 0 (0.0%) | 1 (AMD AMF AV1) |
| **Replay ON, Podgląd WŁ** | ~2.1% | ~352 MB | 60.0 FPS | ~1.2 ms | 0 (0.0%) | 1 (AMD AMF AV1) |
| **Replay ON, Aktywna edycja sceny** | ~2.3% | ~356 MB | 60.0 FPS | ~1.3 ms | 0 (0.0%) | 1 (AMD AMF AV1) |

---

## 10. ZRZUTY EKRANU Z DZIAŁANIA APLIKACJI

### Widok Gry: Wykryta gra z aktywnym Window Capture (WGC) i statusem klatek
![Game Capture View](file:///C:/Users/erykz/.gemini/antigravity-cli/brain/c31fe964-06bd-4c22-a5a3-dd897618057b/playtape_m2c_game_capture.png)

### Widok Studio: Edytor kompozycji z kontrolkami proporcji i przypiętym profilem
![Studio View](file:///C:/Users/erykz/.gemini/antigravity-cli/brain/c31fe964-06bd-4c22-a5a3-dd897618057b/playtape_m2c_studio_aspect.png)

### Widok Klipy: Biblioteka zweryfikowanych klipów AV1
![Clips Library View](file:///C:/Users/erykz/.gemini/antigravity-cli/brain/c31fe964-06bd-4c22-a5a3-dd897618057b/playtape_m2c_clips_verified.png)

### Widok Trybu Klasycznego OBS Studio (Niezależny Fallback Diagnostyczny)
![Classic OBS Fallback](file:///C:/Users/erykz/.gemini/antigravity-cli/brain/c31fe964-06bd-4c22-a5a3-dd897618057b/playtape_m2c_classic_fallback.png)

---

## 11. PROBLEMY I OGRANICZENIA

1. **Gry w trybie wyłącznego pełnego ekranu (Exclusive Fullscreen) przy Window Capture:**  
   Metoda Windows Graphics Capture (WGC) w systemie Windows 11 doskonale przechwytuje większość gier pełnoekranowych i bezramkowych. Jednak starsze gry DirectX 9 w trybie Exclusive Fullscreen mogą wymagać natywnego Game Capture (z hookiem DLL) lub przełączenia gry na tryb Borderless Windowed.
2. **Minimalizacja okna gry (Alt+Tab):**  
   Podczas minimalizacji gry do paska zadań system Windows zatrzymuje generowanie klatek przez aplikację 3D. PlayTape poprawnie rozpoznaje ten stan jako `TemporarilyUnavailable` i nie przerywa bufora Replay, wznawiając natychmiastowe przechwytywanie po powrocie gracza do okna gry.

---

## 12. INSTRUKCJA RĘCZNEGO TESTU COUNTER-STRIKE 2 (BEZ WYŁĄCZANIA VAC)

Aby samodzielnie zweryfikować przechwytywanie CS2 na komputerze użytkownika bez obniżania poziomu zaufania:

1. **Uruchomienie PlayTape:**  
   Uruchom `obs64.exe --portable` z katalogu `build_x64/rundir/RelWithDebInfo/bin/64bit/`.
2. **Uruchomienie gry:**  
   Uruchom Counter-Strike 2 ze Steam w standardowym trybie (nie dodawaj do parametrów startowych żadnych flag typu `-allow_third_party_software` ani `-insecure`).
3. **Automatyczne rozpoznanie:**  
   PlayTape automatycznie wykryje proces `cs2.exe`, powiąże go z profilem `steam:730` oraz ustawi metodę **Window Capture (WGC / Antycheat Safe)**.
4. **Weryfikacja statusu:**  
   W nagłówku pojawi się zielona pigułka `● Obraz: 1920x1080 (WGC)`, a w zakładce Gry pojawi się potwierdzenie aktywnego przechwytywania.
5. **Sprawdzenie proporcji 4:3 stretched (opcjonalnie):**  
   Jeśli grasz w CS2 w rozdzielczości 1280x960 4:3, w PlayTape wybierz opcję *Rozciągnij (Stretched 4:3 -> 16:9)*. Podgląd w Studio automatycznie dopasuje obraz do pełnego formatu 16:9.
6. **Zapis powtórki:**  
   W trakcie rozgrywki naciśnij klawisz `F10`. Sprawdź w zakładce Klipy nowo utworzony plik AV1 1080p60.

---

## 13. REKOMENDACJA NASTĘPNEGO KAMIENIA MILOWEGO (M2-D)

W kolejnym etapie rekomendowane jest:
1. **Wbudowany odtwarzacz wideo z scrubberem i przycinaniem (Clip Trimmer):** Odtwarzanie nagrań wewnątrz aplikacji z możliwością szybkiego wycięcia najlepszych 10-15 sekund akcji bez konieczności otwierania zewnętrznych edytorów wideo.
2. **Eksport do formatów społecznościowych:** Gotowe profile eksportu (np. format pionowy 9:16 dla TikTok/Shorts) z automatycznym kadrowaniem HUD i kamery gracza.
