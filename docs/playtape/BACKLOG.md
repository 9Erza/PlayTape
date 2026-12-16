# PlayTape — Backlog

Karty **otwartych** zadań. Kolejność i stan są w [`ROADMAP.md`](ROADMAP.md). Karty zadań zakończonych są w historii
Git (ich ID w kodzie i PR-ach: `git log --grep <ID>`; pełny backlog sprzed porządków: `git show dbe14ea7b:docs/playtape/BACKLOG.md`).

Format karty: priorytet · rozmiar (S ≤ 0,5 dnia, M ≤ 2 dni, L > 2 dni — dziel na kilka PR) · zależności, potem
kroki i kryteria akceptacji. Zasady wspólne (testy, lokalizacja, gałąź, PR) są w [`AGENTS.md`](../../AGENTS.md).

## Plan UI

Przegląd zrzutów `--ui-tour` z 2026-12-10 (1280×720, 1920×1080).

### Zasady projektu (obowiązują każdą kartę UI)

- Kolory, pismo, odstępy i promienie tylko z tokenów (klasy w `frontend/theme/playtape.qss`, `set_pt_class`).
  Obowiązuje paleta A+ (`@surface@`, `@accentStrong@` itd. z `workspace_theme`, AP-01 #222); wartości hexów
  sprzed A+ nie są już design systemem — jedyne źródło prawdy to tokeny w QSS. Pismo min. 12 px docelowo (UI-13),
  odstępy 4–32 px, promień 8 px (karty poniżej opisują resztówki wobec implementacji A+; mapa: `ROADMAP.md`).
- `check-ui-styles.py` to zapadka: każdy PR UI zmniejsza liczbę stylów inline, kolorów hex i pisma < 12 px, nigdy nie zwiększa.
- Nawigacja po lewej pokazuje aktywny widok, stały nagłówek pokazuje stan powtórek. Elementy równorzędne mają równą
  szerokość i wspólne krawędzie; wideo zachowuje proporcje; kolor statusu ma odpowiednik w tekście.
- Polskie nagłówki zdaniem („Ustawienia nagrywania”), nie Title Case; jedno zdanie opisu pod nagłówkiem.
- Jedna główna (fioletowa) akcja na ekran, reszta drugorzędne lub tekstowe.
- Puste stany mówią, co zrobić, i mają jeden przycisk. Długie nazwy i tłumaczenia mają miejsce na zawinięcie lub elipsę.
- 1920×1080 to też układ docelowy: treść wypełnia ekran, nie wisi w górnej połowie. Fokus klawiatury widoczny.
- Wydajność wygrywa z efektem: żadnych animacji ani timerów, gdy okno ukryte lub zminimalizowane.
- Każda karta UI: przed i po w `scratch\ui-tour` (oba rozmiary), opis zmian w PR, nowe teksty EN+PL.

### UI-05 · Strona główna (Przechwytywanie)
`P1` · `M` · zależności: UI-03a · tylko Windows
Zrobione ([#219](https://github.com/9Erza/PlayTape/pull/219)): tytuł „Nagrywam ostatnie N s”, chipy (enkoder, obraz, bufor, wolne miejsce) otwierające ustawienia,
brak plakietki stanu w nagłówku na tej stronie. Zostało:
- Oś „Długość powtórki” pokazuje, ile bufora jest już zapełnione (wypełnia się od startu), bez timera przy ukrytym oknie.
- Ikona wykrytej gry obok nazwy.
- Pusty stan „Ostatni klip” z klawiszem F8 narysowanym jak klawisz (tour potrzebuje zrzutu bez klipów).
- 1920×1080: siatka wypełnia wysokość (dolna część ekranu jest pusta).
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

## Pozostałe otwarte zadania

### CAP-02 · Pomiary natywnego przechwytywania: reszta
`P2` · `M` · okna na monitorze, tylko gdy właściciel nie gra
- Zrobione 2026-12-16 (wyniki w [`STATUS.md`](STATUS.md)); narzędzie `scripts/bench/measure_capture.py`.
- Zostało: 1% low bez limitu 97,0% względem Game Capture (cel 98%); prawdziwa gra i gra z fokusem; 1440p/4K; nagranie
  120 FPS; NVIDIA i Intel.
- **Akceptacja:** [ ] rzeczywiste wyniki; [ ] przy niespełnionych celach profil ścieżki WGC (bez powrotu do Game Capture).

### PRIV-01 · Sieć przy starcie z `rtmp-services`
`P1` · `S`
- Wyłączyć pobieranie listy serwisów (`ENABLE_SERVICE_UPDATES`) w buildzie PlayTape i poprawić `PRIVACY.md`.
- **Akceptacja:** [ ] zero połączeń przy starcie (test z checklisty „Cisza sieciowa”).

### DEV-05 · `-TourOffscreen` na styk z limitem 180 s
`P3` · `S`
- Tour trwał 178 s; pierwszy start po przebudowie (moduły ok. 49 s) kończy się „TOUR: FAIL (timeout)”.

### REL-22 · Pierwszy start po instalacji bez żadnego okna
`P0` · `S` · wymaga testu zainstalowanej paczki
- 2026-12-16, instalator `0.20.0-alpha.2` (zgodny z wydaniem, pliki zgodne ze stagingiem): dwa starty, żaden nie doszedł
  do okna. Log 1 urywa się po 44 s na `obs-browser`, log 2 po 21 s na `obs-websocket`; brak błędów i zdarzeń awarii.
- Każde dłuższe zatrzymanie pokrywa się ze zdarzeniem Defendera 2010 (analiza w chmurze): 27 w 2 min, wcześniej 0 od
  południa; pliki są niepodpisane. Te same binaria z nowego folderu: pierwszy start 26 s, drugi 0,7 s. Okno powstaje dopiero po
  wszystkich modułach, a ponowne kliknięcie w tym czasie kończy się po cichu.
- **Odtworzone 2026-12-16** na świeżo zbudowanych plikach (`--portable`): pierwszy start 41 s do „Startup complete”
  (zacięcia po 5–11 s przy ładowaniu modułów, 24 zdarzenia 2010 w tym oknie), drugi ok. 2 s. Zainstalowana alpha.2
  uruchomiona ponownie: okno po 8,8 s, drugie kliknięcie przywraca to samo okno. Zawieszenie się nie powtórzyło.
- **Paczka z gałęzi zainstalowana na alpha.2:** pierwszy start — okno startowe po 10,9 s, główne po 31,5 s. Przez
  pierwsze ok. 11 s nie ma niczego (program się jeszcze nie wykonuje, więc kod aplikacji tego nie obejmie).
- **Niepotwierdzone:** czy przerwane starty po instalacji doszłyby do końca; czysta instalacja. Defendera nie
  wyłączano, więc związek z nim to zbieżność w czasie (zdarzenia 2010 przy każdym wolnym starcie).
- Łagodzenie: okno „Uruchamianie…” przed ładowaniem modułów (nie przy starcie do zasobnika). Czas startu skróciłby
  podpis (REL-02) lub mniej modułów (B-01).
- **Akceptacja:** [x] test headless okna startowego; [ ] sekcja REL-22 w checkliście na zainstalowanej paczce.

### DEV-08 · Uruchomienie `--portable` pisze diagnostykę do `%APPDATA%`
`P2` · `S`
- `DiagnosticsService::initialize` rozpoznaje tryb przenośny tylko po pliku `portable_mode.txt`, nie po `--portable`:
  logi i raporty awarii z testów deweloperskich lądują w `%APPDATA%\PlayTape` właściciela.
- **Akceptacja:** [ ] przy `--portable` nic nie powstaje w `%APPDATA%\PlayTape`; [ ] test.

### AUD-01 · Zabezpieczenia lokalnych wejść
`P2` · `L` · audyt 2026-12-15 (`1a94ca2`), szczegóły w raporcie audytu poza repo
- PT-SEC-01..08, MU-C-06, MU-C-08, MU-C-18.
- **Akceptacja:** [ ] test dla każdej poprawionej pozycji.

### AUD-02 · Narzędzia wydania i paczki
`P2` · `M` · audyt 2026-12-15
- DS-SC-01..08, DS-SC2-10..11, MU-VSC-01..05, PT-SYS-14, PT-SYS-15, DS-SC2-03.

### AUD-03 · Izolacja testów i fałszywe PASS
`P2` · `M` · audyt 2026-12-15
- MU-T-01..14, DS-SC2-04..09.

### AUD-04 · Poprawność i odporność
`P2` · `L` (dzielić) · audyt 2026-12-15
- MU-VL-01 (druga instancja nie kończy się) najpierw; potem DS-V*, MU-C*, MU-F*, MU-V*, PT-SYS-01..11, 17, 18, DS-SC2-01..02.
- Kwestie licencyjne: [`LICENSING.md`](LICENSING.md) §3 (bez zmiany licencji bez decyzji właściciela); podpis: REL-02.

### QA-07 · Rozbicie ścieżek nagrywania
`P3` · `M` · wymaga testu w grze
- `CaptureStateManager::tick` i `ReplayController::handle_frontend_event`: decyzje do czystego kodu z testami, potem krótsze funkcje.
- Stan: QA-07a ([PR #199](https://github.com/9Erza/PlayTape/pull/199)) i QA-07b ([PR #200](https://github.com/9Erza/PlayTape/pull/200))
  gotowe, **niezmergowane** — czekają na test w grze (sekcje w [`MANUAL_TEST_CHECKLIST.md`](MANUAL_TEST_CHECKLIST.md) w tych PR).
- **Akceptacja:** [ ] testy decyzji; [ ] Code Health obu plików rośnie; [ ] ręczny test przechwytywania i zapisu.

### UX-23 · Przebieg w grze i wydajność
`P1` · `M` · tylko właściciel
- Ścieżka gra → bufor → klip → biblioteka → przycięcie → gotowy plik. CPU/RAM w spoczynku i FPS/frametime w grze
  z buforem i bez.
- **Akceptacja:** [ ] dwie gry z różnymi metodami przechwytywania; [ ] biblioteka ≥ 300 klipów; [ ] wyniki, sprzęt i ograniczenia w `STATUS.md`.

### UX-24 · Materiały projektu i paczki
`P2` · `M` · zależności: UX-23
- Aktualne zrzuty z gotowego interfejsu dla README i erza.studio; ZIP i instalator z weryfikacją paczek.
- **Akceptacja:** [ ] instalacja → pierwsze uruchomienie → zapis → eksport → odinstalowanie. Publikacja: decyzja właściciela.

### WIN-02 · Start okna i podgląd tylko w sesji Studio
P1 · start Windows, Classic i zasobnik
- Po inicjalizacji używaj jednej decyzji o pokazaniu okna. Start do zasobnika wymaga dostępnej ikony. Przy awarii inicjalizacji pokaż okno awaryjne.
- Podgląd w PlayTape jest opcją bieżącej wizyty w Studio. Skróty i menu używają tej samej ścieżki. Zapisane wartości starszych wersji są ignorowane. Classic korzysta ze swojego stanu podglądu.
- **Dopisane w audycie:** `PlayTapeWorkspace::should_start_hidden(...)` jest czystą funkcją i ma testy
  dla zwykłego startu, Classic, zasobnika, braku ikony i nieudanej inicjalizacji. Wejście do PlayTape
  wyłącza podgląd Classic, żeby nie renderował się ukryty pod workspace. Testy izolowanego widgetu
  przechodzą; faktyczna widoczność okna, tray i przejście Classic: **NOT TESTED** (zakaz uruchamiania aplikacji).
- Akceptacja obejmuje zwykły start, Classic, start do zasobnika, brak ikony, zmianę karty i powrót z zasobnika.

### P-01 · Pomiar wpływu na FPS (P-1)
`P1` · **tylko właściciel** · PresentMon/CapFrameX, `scripts/measure-fps.ps1`:
CS2 1080p, 3 przebiegi × 60 s: bez PlayTape / PlayTape bufor AV1 / H.264. Wynik (avg FPS, 1% low,
frametime p99) do `STATUS.md`.

### M6-T · Test z czystego klonu
`P1` · tylko właściciel
- Świeży build z czystego klonu i przejście [`MANUAL_TEST_CHECKLIST.md`](MANUAL_TEST_CHECKLIST.md).

### B-01 · Wariant „slim” (B-1)
`P2` · `M` · zależności: **DEC-3**
- Preset CMake `windows-x64-slim`: **CEF zostaje (DEC-3)**, bez opcjonalnych integracji broadcast
  (AJA, DeckLink), VLC, WebSocket/WebRTC, jeśli właściciel je zaakceptuje. Skrypt pakujący z
  parametrem `-Variant slim`; nie zmieniać domyślnej paczki bez decyzji.
  Zmierzyć (właściciel): rozmiar, RAM w idle, czas startu — tabela do `STATUS.md`.
- **Inwentaryzacja 2026-11-29:** staging 511 MB, z tego `obs-browser` (CEF) 359 MB (70%). Kandydaci bez CEF
  (AJA, DeckLink, VLC, obs-websocket, obs-webrtc, obs-vst, nv-filters, frontend-tools, obs-scripting) dają ok. 20–30 MB.
  Higiena paczki: sprawdzić, czy `obs64.exe` jest potrzebny, i nie pakować `obs-qsv-test.exe` bez powodu
  (REL-14 dodał próbniki celowo). RAM i czas startu wariantu slim: **niezmierzone**.

### REL-02 · Podpis kodu
`P1` · tylko właściciel — certyfikat OV/EV lub Azure Trusted Signing; procedura w [`release/RELEASE.md`](release/RELEASE.md).

### REL-17 · Zintegrowany kandydat pierwszej alfy

Złożyć instalator, archiwum źródeł i sumy z jednego przebiegu. Skrypt wydania
ma weryfikować staging z bieżącą instalacją i odrzucać próbę publikacji bez
pasującego archiwum i manifestu. README i notatki muszą odzwierciedlać faktyczny
stan pobrania. Odbiór w grze, podpis i publiczny dostęp do źródeł są osobnymi bramkami.
- Stan 2026-12-15: paczki zbudowane z jednego commita, `verify-package.ps1` (z instalacją) PASS, źródła zależności
  dołączane przez `release.ps1`. Wydanie jest niepodpisane (decyzja właściciela); odbiór w grze i inne GPU: NOT TESTED.

## Decyzje właściciela (agent ich nie podejmuje)

| ID | Pytanie | Rekomendacja audytu |
|---|---|---|
| DEC-1 | Domyślny kodek | H.264 (sprzętowy), AV1/HEVC jako opcja |
| DEC-2 | Domyślny skrót zapisu | wybór w kreatorze; domyślnie np. F8 (nie F10; unikać Alt+F9/Alt+F10 zajętych przez NVIDIA) |
| DEC-3 | Wariant slim bez CEF/usług streamingowych | Tak, jako domyślna paczka; pełna jako opcja |
| DEC-4 | CI | Linux CI dla logiki (tanie) + ewentualnie self-hosted runner |
| DEC-5 | Kiedy repo publiczne | Przed pierwszą publiczną binarką (wymóg GPL) |
| DEC-6 | Sprawdzanie aktualizacji (sieć) | Opt-in, tylko powiadomienie |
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
- **DEC-7 (2026-12-15):** brak monetyzacji, sprzedaży i płatnych funkcji; projekt darmowy i hobbystyczny.
- **DEC-8 (2026-11-27):** Studio ukryte domyślnie, włączane w Ustawieniach → Zaawansowane.
- **DEC-9 (2026-12-10):** Smart Clips **zostają widoczne, ale wyszarzone** jako funkcja eksperymentalna. Użytkownik musi
  ją świadomie włączyć w ustawieniach, po ostrzeżeniu, że nie była odpowiednio przetestowana ani zabezpieczona i nie wiadomo,
  jak zareagują na nią gry. Nie chowamy jej.
