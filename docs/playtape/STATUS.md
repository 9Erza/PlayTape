# PlayTape — Stan projektu (STATUS)

> Stan dziś i dziennik bieżącego miesiąca. Co robić dalej: [`ROADMAP.md`](ROADMAP.md).
> Starsze dzienniki i raporty są w historii Git (`git log -p -- docs/playtape/STATUS.md`;
> wpisy z listopada: `git show dbe14ea7b:docs/playtape/archive/STATUS_2026-11.md`).

**Ostatnia aktualizacja:** 2026-12-16
**Wersja:** `0.20.0-alpha.3`, niepodpisany Prerelease z jednym instalatorem ([wydanie](https://github.com/9Erza/PlayTape/releases/tag/v0.20.0-alpha.3))
**Baza OBS:** `33.0.1` (`65c320b`)
**Repo:** https://github.com/9Erza/PlayTape (publiczne), gałąź `main`. CI: `playtape-logic.yml`
(Linux: logika z `-Werror` i ASan/UBSan, `check-locale.py --strict`, testy narzędzi wydania).
**Charakter:** darmowy, hobbystyczny projekt open source, niezależny fork OBS Studio; bez monetyzacji (DEC-7, 2026-12-15).

## Produkt w skrócie

Fork OBS Studio z własnym interfejsem Qt 6; cała logika i UI PlayTape są w `plugins/playtape-core`
(mapa: [`ARCHITECTURE.md`](ARCHITECTURE.md)). Działa dziś:

- **Bufor powtórek** startuje sam z grą; zapis skrótem (Alt+0), krótki klip (Shift+F8), „Oznacz moment”
  (Ctrl+F8), toast nad grą, dźwięki, podsumowanie sesji, powiadomienia o nieudanym zapisie i utracie obrazu.
- **Biblioteka:** skan w tle, rejestracja klipu bez blokowania UI (PERF-03), miniatury i podgląd po najechaniu,
  grupy dat, ikony gier, nazwy „<gra> data”, foldery per gra i limit rozmiaru z Koszem (opcje).
- **Edytor i odtwarzacz:** dekodowanie poza wątkiem UI (D3D11VA dla 4K AV1), J/K/L, zoom osi, pasek klatek,
  znaczniki, eksport „Do udostępnienia” 10/50 MB z kontrolą rozmiaru i awaryjnym eksportem programowym.
- **Wykrywanie gier:** Steam, Epic, GOG, Ubisoft, EA app, Battle.net, Xbox, lista znanych gier, pytanie
  „czy to gra?”, lista „nigdy nie nagrywaj”. Smart Clips: CS2 i Dota 2 (GSI, cfg instalowany tylko jawnie), LoL.
- **Okno:** własne okno PlayTape (OBS ukryty jako silnik), własny pasek tytułu, Studio (sceny, źródła,
  Właściwości/Filtry w stylu PlayTape), kreator pierwszego uruchomienia, zasobnik.
- **Bez sieci bez zgody:** aktualizacje opt-in, tylko powiadomienie (GitHub Releases). Pełna lokalizacja EN/PL.

## Co jest zweryfikowane, a co nie

| Obszar | Stan |
|---|---|
| Pełny build Windows (VS 2026, MSVC 19.52) z presetu, `agent-check.ps1` | **PASS** 2026-12-15 (RESULT: GREEN, `test-playtape-core` 0 porażek) |
| `playtape-logic` + ctest, `check-locale.py --strict`, testy narzędzi wydania | PASS lokalnie i w CI (Linux: g++, clang++, ASan/UBSan) |
| Zrzuty UI (`-TourOffscreen`, 185 PNG, 5 rozmiarów od 960×540) | PASS 2026-12-15; strony Ustawień bez przycinania w 960×540 i przy skali 150% (APP-05c) |
| Paczka i instalator `0.20.0-alpha.3` | `verify-package.ps1 -NoInstall` i aktualizacja istniejącej instalacji PASS 2026-12-16 (pierwszy start: okno startowe po 11 s, główne po 46 s); instalacja z odinstalowaniem i czysty Windows 11 **NOT TESTED** |
| Gra (ETS2, menu, bez wczytywania zapisu), RX 9070 XT, AV1 1080p60 | PASS 2026-12-15: auto-start bufora, Alt+0 (41 s), Shift+F8 (30 s), nagranie Ctrl+Shift+R (53 s), alt-tab; eksport „do 10 MB” → 8,4 MB. Dźwięk systemu −29 dB |
| FPS (P-01, PresentMon, 40 s, menu ETS2) | bez PlayTape 280 / 1% low 271; bufor 280 / 268,5; bufor + nagrywanie 280 / 270; PlayTape ok. 12 % jednego rdzenia, 290 MB |
| Przechwytywanie (CAP-02, aplikacja testowa D3D11, 1080p, nagranie 60 FPS, 3 × 45 s) | 2026-12-16, RX 9070 XT, PlayTape Window Capture: średni FPS 99,5% OBS Game Capture, 1% low 97,0% bez limitu i 99,9% przy 144 FPS, powtórzone klatki 0% (oficjalny OBS WGC: 1,4% / 11,8%). Cel 1% low ≥ 98% bez limitu **niespełniony** |
| Idle (`measure-idle.ps1`) | 2026-11-28: okno po 1431 ms, 265 MB, 0,55 % CPU |
| Jazda w grze, 720p30, Studio z podglądem, mikrofon z sygnałem, eksport 50 MB, restart gry | **NOT TESTED** |
| NVIDIA / Intel, anti-cheat, CAP-01 poza menu ETS2 (rozgrywka, inne gry), CS2 na żywo, DPI na prawdziwym Windows 125/150 %, podpis kodu | **NOT TESTED** (alfa jest niepodpisana z decyzji właściciela) |
| Gry inne niż ETS2/CS2/LoL; GOG, Ubisoft, EA app, Battle.net, Xbox | **NOT TESTED** w grze |

**Odbiór właściciela 2026-11-29:** wszystkie dotychczasowe pozycje 🧪 zaakceptowane bez dodatkowych testów.
Są zamknięte decyzją, ale technicznie nieprzetestowane w grze.

## Otwarte sprawy

- **REL-22:** poprawka wydana w alpha.3; zostaje test czystej instalacji i startu w grze.
- **Licencje:** źródła CEF/Chromium nie są plikami wydania; ocena prawna całości nie była robiona przez prawnika ([`LICENSING.md`](LICENSING.md) §3).
- **Tylko właściciel:** testy na sprzęcie z [`MANUAL_TEST_CHECKLIST.md`](MANUAL_TEST_CHECKLIST.md), REL-02 (certyfikat, opcjonalny), B-01 (DEC-3).
- **Właściciel może grać na tym PC:** bez okien PlayTape, bez `-Tour` (tylko `-TourOffscreen`), bez zabijania jego PlayTape
  (szczegóły w `AGENTS.md`). `C:\PlayTapeTest` (klipy testowe ETS2) właściciel usuwa sam.
- `/wd4244` dla `libobs/obs-properties.c` (BUILD-01) usunąć po poprawce w upstream OBS.
- Kolejność pracy: [`ROADMAP.md`](ROADMAP.md).

## Dziennik zmian (2026-12)

Najnowsze na górze; zasady wpisów w [`AGENTS.md`](../../AGENTS.md).

**2026-12-16 · DEV-08.** [PR #265](https://github.com/9Erza/PlayTape/pull/265): `--portable` nie pisze już diagnostyki ani raportów awarii do `%APPDATA%\PlayTape` (jedna reguła jak w OBS), testy logują do folderu tymczasowego. Build, testy i `agent-check` GREEN; tour offscreen z `--portable` (exit 0, 179 s) nic nie zapisał w `%APPDATA%`. **NOT TESTED**: instalacja bez `--portable`, okno na żywo.

**2026-12-16 · REL-23.** Opublikowane [`0.20.0-alpha.3`](https://github.com/9Erza/PlayTape/releases/tag/v0.20.0-alpha.3) (commit `83d2aee22`, jeden instalator, suma na GitHubie zgodna z lokalną). `agent-check.ps1` GREEN, paczka zainstalowana na istniejącej wersji. **NOT TESTED**: czysty Windows 11, instalacja z odinstalowaniem, gra, SmartScreen.

**2026-12-16 · REL-22.** Alpha.2 z instalatora: proces bez okna. Logi i zdarzenia wskazują na powolny pierwszy start (skany Defendera niepodpisanych plików), nie awarię; dodane okno „Uruchamianie…”. Po graniu odtworzone: pierwszy start nowych plików 41 s, drugi 2 s; `agent-check.ps1` GREEN, okno startowe widać przed głównym, zainstalowana alpha.2 wstaje. Paczka z gałęzi na alpha.2: okno startowe po 11 s, główne po 32 s. **NOT TESTED**: czysta instalacja, gra.

**2026-12-16 · REL-21.** Wydanie `0.20.0-alpha.2`: jeden instalator, źródła linkowane w opisie (poprawiony martwy adres CEF); na życzenie właściciela usunięte załączniki alpha.1. Paczka sprawdzona `verify-package.ps1` z instalacją. **NOT TESTED**: czysty Windows 11, SmartScreen.

**2026-12-16 · CAP-02 (część).** Nowy zestaw `scripts/bench` i 36 serii na RX 9070 XT; znaleziony i naprawiony powód powtórzonych klatek w WGC (`MinUpdateInterval`). Tabela wyżej. **NOT TESTED**: prawdziwa gra, aplikacja testowa z fokusem klawiatury (w pomiarach go nie miała), 1440p/4K, nagranie 120 FPS, inne GPU.

**2026-12-16 · CAP-01.** Usunięte OBS Game Capture (źródło, hooki, pakowanie; stare sceny → Window Capture), PT-SYS-16 (domyślny enkoder sprzętowy wg zarejestrowanych ID), bez `SeDebugPrivilege` i wtyczek innych firm, `check_injection.py` w bramkach. RX 9070 XT: build, testy, tour offscreen, pełne `verify-package.ps1` z instalacją, aktualizacja usuwa stare hooki; menu ETS2: migracja sceny, auto-bufor, 3 klipy AV1 z dźwiękiem gry, brak hooków w procesie. **NOT TESTED**: rozgrywka, inne gry, mikrofon, aktualizacja z prawdziwej 0.20.0-alpha.1, NVIDIA/Intel.

**2026-12-15 · REL-20.** Strona PlayTape na erza.studio ([erza-studio-pages#10](https://github.com/9Erza/erza-studio-pages/pull/10)) pokazuje prawdziwy interfejs A++ w EN i PL (tour offscreen z przykładowymi klipami; `PLAYTAPE_UI_TOUR_LOCALE=en-US` daje też angielskie tytuły klipów, `PLAYTAPE_UI_TOUR_WEBP=<jakość>` zapisuje WebP). Notatki wydania PL/EN poprawione na rzeczywiste nazwy plików sum; do `v0.20.0-alpha.1` dodany osobny plik z brakującymi notami licencyjnymi, binaria nietknięte. **NOT TESTED**: strona na żywo w przeglądarce po wdrożeniu.

**2026-12-15 · APP-05c.** Strony Ustawień mieszczą się w oknie 960×540 i przy skali 150%: Diagnostyka używa `TwoColumns`, pole „sprawdzaj przy starcie” jest przełącznikiem, przyciski eksportu w siatce 2×2, instalatory cfg Smart Clips jeden pod drugim. Nowy test zachowania (6 stron × szerokość 585/800/1100 × tekst 100/125/150%, prawdziwe fonty `minimal:enable_fonts`) oblewa starą Diagnostykę; rendery 960×540 i `QT_SCALE_FACTOR=1.5` obejrzane. **NOT TESTED**: Windows z prawdziwym DPI, okno na żywo.

**2026-12-15 · REL-19.** [#258](https://github.com/9Erza/PlayTape/pull/258): techniczny audyt licencji (nie porada prawna), jedyne miejsce faktów: [`LICENSING.md`](LICENSING.md) §3. FFmpeg 8.1.2 jest zbudowany z `--enable-gpl --enable-version3`, więc paczka binarna jest na GPL-3.0; w paczce brakowało tekstów OFL (czcionki Red Hat), Lucide i not kodu wbudowanego w Qt, teraz są w `licenses/` (`verify-package.ps1` je wymaga); wydanie `0.20.0-alpha.1` dostaje je jako osobny plik. Decyzja właściciela: brak monetyzacji (DEC-7). **NOT TESTED**: ocena prawna przez prawnika; źródła CEF/Chromium nie są plikami wydania.

**2026-12-15 · REL-18.** [#257](https://github.com/9Erza/PlayTape/pull/257): źródła zależności z manifestu `release/dependency-sources.json` (pobranie do `.part`, weryfikacja sum treści archiwum odpornych na zmianę bajtów przez GitHub, atomowe przeniesienie), wydanie zawsze najpierw jako draft i dopiero po sprawdzeniu wszystkich plików (`Assert-ReleaseAssets`) publikowane. `test-release-guards.ps1` 25 PASS, `test_dependency_sources.py` 11 testów, CI zielone. **NOT TESTED**: żywy upload draftu.

**2026-12-15 · REL-17 (publikacja).** `v0.20.0-alpha.1` opublikowane jako **niepodpisany Prerelease** (decyzja właściciela; commit `8ace0f01c`): instalator, wersja przenośna, źródła PlayTape, 10 archiwów źródeł zależności, sumy SHA-256. Strona erza.studio ma status „FIRST ALPHA”. **NOT TESTED**: instalacja na czystym Windows 11 poza tą maszyną, SmartScreen.

**2026-12-15 · REL-01, REL-17.** `fetch-dependency-sources.ps1` pobiera źródła FFmpeg, x264, LAME, Qt, SRT, libdatachannel i `obs-deps` z SHA-256, a `release.ps1` dołącza je do wydania (bez nich publikacja jest blokowana); poprawka kolumn ustawień przy 1024 px (#254); README z nowymi zrzutami (dane przykładowe) i notatki z uczciwymi ograniczeniami. Kandydat z jednego commita zbudowany, `verify-package.ps1` z instalacją i odinstalowaniem PASS, wersja przenośna przeszła tour offscreen. Niepodpisane (decyzja właściciela). **NOT TESTED**: jazda w grze, NVIDIA/Intel, mikrofon, anti-cheat.

**2026-12-15 · QA-07a/b, QA-14a, P-01.** PR #199, #200, #201 zmergowane, każdy po własnym buildzie i teście w ETS2 (menu, bez wczytywania zapisu, folder testowy `C:\PlayTapeTest`): auto-start bufora, Alt+0 (41 s) i Shift+F8 (30 s), ręczne nagranie Ctrl+Shift+R (53 s), alt-tab; klipy AV1 1080p60 + AAC sprawdzone ffprobe, poziom dźwięku −29 dB, eksport „do 10 MB” → 8,4 MB H.264 720p. FPS (PresentMon, 40 s, menu ETS2, RX 9070 XT): bez PlayTape 280 / 1% low 271; bufor 280 / 268,5; bufor + nagrywanie 280 / 270. PlayTape ok. 12 % jednego rdzenia, 290 MB. **NOT TESTED**: jazda w grze, 720p30, Studio podgląd on/off, mikrofon, eksport 50 MB, restart gry.
**2026-12-15 · APP-05.** Ustawienia A++ (nawigacja z ikonami, dwie kolumny kart, przełączniki, klawisze skrótów jako keycapy, Smart Clips i Diagnostyka), kreator w 4 krokach (karta ze skrótem, stopka „Krok n z 4”, informacja o prywatności) i ikona usuwania na liście „Nigdy nie nagrywaj”. Testy 0 błędów, CodeScene OK, rendery porównane z makietami 28–38. **NOT TESTED**: żywe okna, DPI 125/150, strona Gry i okna dialogowe wg makiet 39–41 tylko częściowo.
**2026-12-15 · APP-04.** Studio A++ (listy scen i warstw z okiem i kłódką, pasek akcji pod podglądem, stan pustej sceny) i mikser A++ (trzy kanały z pionowymi miernikami i suwakami, panel ścieżek, czystego głosu i skrótu). Skrót „mikser” otwiera teraz tę stronę. Testy 0 błędów, CodeScene OK, rendery porównane z makietami 21–27 i 46. **NOT TESTED**: żywy podgląd, prawdziwe źródła, poziomy dźwięku.

**2026-12-15 · APP-03.** Odtwarzacz i edytor A++ (pełny ekran z nakładką, oś czasu z uchwytami i powiększeniem, panel eksportu ze stanami). Naprawione ucinanie przycisków: motyw OBS wymuszał ich wysokość 24 px. Testy 0 błędów, CodeScene OK, rendery porównane z makietami 13–20. **NOT TESTED**: prawdziwe nagrania, dźwięk, pełny ekran w widocznym oknie.

**2026-12-10…14 · zwinięte wpisy** (szczegóły: PR-y #151–#247 i `git log -p -- docs/playtape/STATUS.md`). Decyzje i fakty, które zostają:
- **DEC-9** (2026-12-10): Smart Clips widoczne, ale wyszarzone jako eksperymentalne; zgoda jest wymagana, stare konfiguracje wyłączone raz (UI-04). Dota 2 i LoL działają jak CS2 (GSI, cfg instalowany tylko jawnie).
- **Repo publiczne** (REL-01, 2026-12-11): potwierdzone przez właściciela; dokumentacja uporządkowana (DOC-01/02), `AGENTS.md` jedynym źródłem instrukcji, wpisy z listopada w Git.
- **Bezpieczeństwo nagrań** (QP-07, #243; QA-28a, #217): wszystkie usunięcia idą przez Kosz i `recycle_bin_accepts()`, API nie umie usunąć na stałe. **NOT TESTED**: dysk bez Kosza.
- **Wydajność:** zminimalizowane okno zatrzymuje renderowanie (PERF-04); klip po zapisie rejestrowany poza wątkiem UI (PERF-03); diagnostyka i eksport raportu pokazują prawdziwy stan (QA-25a/27a, L-14).
- **Jakość kodu** (QA-01…QA-24, QP-04): audyt CodeScene i rozbicie dużych plików (`playtape_workspace`, `recording_page`, biblioteka, edytor, odtwarzacz, `plugin_main`, menedżery); stan i kolejka w [`CODEHEALTH_PROGRESS.md`](CODEHEALTH_PROGRESS.md). Naprawiony crash eksportu (QA-22a).
- **Program A+ (AP-01…AP-08b, 2026-12-13/14)** zamknięty audytem DPI/EN tourami offscreen (EN przez `PLAYTAPE_UI_TOUR_LOCALE`, DPI przez `QT_SCALE_FACTOR`); program **A++ (APP-01…05)** zaakceptowany przez właściciela 2026-12-14, mockupy w `PlayTape.pen`.
- **Tour i testy bez okien** (DEV-04/05/07, QP-08/09, UI-02): `agent-check.ps1 -TourOffscreen`, tour z przykładowymi klipami, ciche testy.

## Historia wersji

| Wersja | Data | Zawartość |
|---|---|---|
| 0.20.0-alpha.3 | 2026-12-16 | Okno „Uruchamianie…” przy starcie ([notatki](release/0.20.0-alpha.3_NOTES.md)) |
| 0.20.0-alpha.2 | 2026-12-16 | Bez Game Capture i wstrzykiwania, poprawka powtórzonych klatek; jeden instalator, źródła linkowane ([notatki](https://github.com/9Erza/PlayTape/releases/tag/v0.20.0-alpha.2)) |
| 0.20.0-alpha.1 | 2026-12-15 | Pierwsza alfa, niepodpisany Prerelease; A++ UI, źródła zależności i sumy w wydaniu ([PR #257](https://github.com/9Erza/PlayTape/pull/257)); pliki usunięte 2026-12-16 |
| 0.19.0 | 2026-11-28 | REL-08: lokalne paczki portable i instalator ([PR #83](https://github.com/9Erza/PlayTape/pull/83)) |
| 0.15–0.18 | 2026-11-13/14 | Silnik nagrywania, profile kodowania, redesign UI, stabilność, profile per gra |
| 0.10–0.14 | 2026-11-13 | Instalator, diagnostyka, aktualizacje, Smart Clips |
| < 0.10 | 2026-11-11/12 | Fundament, wykrywanie gier, replay, workspace, audio, klipy, tray |
