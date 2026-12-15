# PlayTape — Stan projektu (STATUS)

> Stan dziś i dziennik bieżącego miesiąca. Co robić dalej: [`ROADMAP.md`](ROADMAP.md).
> Starsze dzienniki i raporty są w historii Git (`git log -p -- docs/playtape/STATUS.md`;
> wpisy z listopada: `git show dbe14ea7b:docs/playtape/archive/STATUS_2026-11.md`).

**Ostatnia aktualizacja:** 2026-12-14
**Wersja:** `0.20.0-alpha.1` (kandydat, niepublikowany; poprzednia `0.19.0-m12`)
**Baza OBS:** `33.0.1` (`65c320b`)
**Repo:** https://github.com/9Erza/PlayTape (publiczne), gałąź `main`. CI: `playtape-logic.yml`
(Linux: logika z `-Werror` i ASan/UBSan, `check-locale.py --strict`).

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
| Pełny build Windows (VS 2026, MSVC 19.52) z samego presetu | **PASS** 2026-12-10 (BUILD-01), 0 ostrzeżeń |
| `test-playtape-core` | **PASS, 0 porażek** 2026-12-10 (T-09, MSVC RelWithDebInfo) |
| `playtape-logic` + ctest | PASS na Windows (MSVC, od DEV-06 naprawdę przebudowane) i w CI na Linuksie (g++, clang++, ASan/UBSan) |
| `check-locale.py --strict` | PASS (lokalnie i w CI) |
| Zrzuty UI (`--ui-tour`, 55 PNG + `index.html` od UI-02) | Bez okien (`-TourOffscreen`): PASS 2026-12-10, 55 PNG z przykładowymi klipami. Pełny z oknami: ostatnio PASS 2026-11-29 (52 PNG przed DEV-05) |
| Idle (`measure-idle.ps1`) | 2026-11-28: okno po 1431 ms, 265 MB prywatnej pamięci, 0,55 % CPU |
| Nagrywanie i zapis w prawdziwej grze po zmianach M6–2026-12 | **NOT TESTED** (`MANUAL_TEST_CHECKLIST.md`) |
| Wpływ na FPS (P-01), anti-cheat (C-06), DPI/Snap, podpis kodu | **NOT TESTED** |
| Gry inne niż CS2/LoL; GOG, Ubisoft, EA app, Battle.net, Xbox | **NOT TESTED** w grze |
| Instalator alfy na czystym Windows 11 (REL-10..12) | Statycznie PASS; instalacja w VM **NOT TESTED** |

**Odbiór właściciela 2026-11-29:** wszystkie dotychczasowe pozycje 🧪 zaakceptowane bez dodatkowych testów.
Są zamknięte decyzją, ale technicznie nieprzetestowane w grze.

## Otwarte sprawy

- **Mikrofon:** nagrywanie mikrofonu z kontrolowanym sygnałem **NOT TESTED** (QA-14a zmergowany po teście gry i dźwięku systemu).
- **Kolejność pracy:** [`ROADMAP.md`](ROADMAP.md) (po programie A+: resztówki kart UI-05…UI-15 wg mapowania pod tabelą planu oraz audyt jakości QP).
- **Tylko właściciel:** M6-T (test w grze), P-01 (FPS), PERF-03 w grze, źródła gotowych zależności (GPL),
  REL-02 (certyfikat), B-01 (DEC-3). Publikacja alfy: **NO-GO** do odbioru na czystym Windows, źródeł zależności i REL-02.
- **Właściciel może grać na tym PC:** bez okien PlayTape, bez `-Tour` (tylko `-TourOffscreen`), bez zabijania jego PlayTape
  (szczegóły w `AGENTS.md`).
- `/wd4244` dla `libobs/obs-properties.c` (BUILD-01) usunąć po poprawce w upstream OBS.

## Dziennik zmian (2026-12)

Najnowsze na górze; zasady wpisów w [`AGENTS.md`](../../AGENTS.md).

**2026-12-15 · APP-05c.** Strony Ustawień mieszczą się w oknie 960×540 i przy skali 150%: Diagnostyka używa `TwoColumns`, pole „sprawdzaj przy starcie” jest przełącznikiem, przyciski eksportu w siatce 2×2, instalatory cfg Smart Clips jeden pod drugim. Nowy test zachowania (6 stron × szerokość 585/800/1100 × tekst 100/125/150%, prawdziwe fonty `minimal:enable_fonts`) oblewa starą Diagnostykę; rendery 960×540 i `QT_SCALE_FACTOR=1.5` obejrzane. **NOT TESTED**: Windows z prawdziwym DPI, okno na żywo.

**2026-12-15 · REL-01, REL-17.** `fetch-dependency-sources.ps1` pobiera źródła FFmpeg, x264, LAME, Qt, SRT, libdatachannel i `obs-deps` z SHA-256, a `release.ps1` dołącza je do wydania (bez nich publikacja jest blokowana); poprawka kolumn ustawień przy 1024 px (#254); README z nowymi zrzutami (dane przykładowe) i notatki z uczciwymi ograniczeniami. Kandydat z jednego commita zbudowany, `verify-package.ps1` z instalacją i odinstalowaniem PASS, wersja przenośna przeszła tour offscreen. Niepodpisane (decyzja właściciela). **NOT TESTED**: jazda w grze, NVIDIA/Intel, mikrofon, anti-cheat.

**2026-12-15 · QA-07a/b, QA-14a, P-01.** PR #199, #200, #201 zmergowane, każdy po własnym buildzie i teście w ETS2 (menu, bez wczytywania zapisu, folder testowy `C:\PlayTapeTest`): auto-start bufora, Alt+0 (41 s) i Shift+F8 (30 s), ręczne nagranie Ctrl+Shift+R (53 s), alt-tab; klipy AV1 1080p60 + AAC sprawdzone ffprobe, poziom dźwięku −29 dB, eksport „do 10 MB” → 8,4 MB H.264 720p. FPS (PresentMon, 40 s, menu ETS2, RX 9070 XT): bez PlayTape 280 / 1% low 271; bufor 280 / 268,5; bufor + nagrywanie 280 / 270. PlayTape ok. 12 % jednego rdzenia, 290 MB. **NOT TESTED**: jazda w grze, 720p30, Studio podgląd on/off, mikrofon, eksport 50 MB, restart gry.
**2026-12-15 · APP-05.** Ustawienia A++ (nawigacja z ikonami, dwie kolumny kart, przełączniki, klawisze skrótów jako keycapy, Smart Clips i Diagnostyka), kreator w 4 krokach (karta ze skrótem, stopka „Krok n z 4”, informacja o prywatności) i ikona usuwania na liście „Nigdy nie nagrywaj”. Testy 0 błędów, CodeScene OK, rendery porównane z makietami 28–38. **NOT TESTED**: żywe okna, DPI 125/150, strona Gry i okna dialogowe wg makiet 39–41 tylko częściowo.
**2026-12-15 · APP-04.** Studio A++ (listy scen i warstw z okiem i kłódką, pasek akcji pod podglądem, stan pustej sceny) i mikser A++ (trzy kanały z pionowymi miernikami i suwakami, panel ścieżek, czystego głosu i skrótu). Skrót „mikser” otwiera teraz tę stronę. Testy 0 błędów, CodeScene OK, rendery porównane z makietami 21–27 i 46. **NOT TESTED**: żywy podgląd, prawdziwe źródła, poziomy dźwięku.

**2026-12-15 · APP-03.** Odtwarzacz i edytor A++ (pełny ekran z nakładką, oś czasu z uchwytami i powiększeniem, panel eksportu ze stanami). Naprawione ucinanie przycisków: motyw OBS wymuszał ich wysokość 24 px. Testy 0 błędów, CodeScene OK, rendery porównane z makietami 13–20. **NOT TESTED**: prawdziwe nagrania, dźwięk, pełny ekran w widocznym oknie.

**2026-12-14 · APP-02.** Właściciel zaakceptował APP-01 (#247 zmergowany). Biblioteka A++ (karty, lista-tabela, filtry, stan bez wyników, jedno menu dla kart i wierszy) i czcionki Red Hat wbudowane w moduł (motyw OBS nadpisywał rodzinę). `agent-check -TourOffscreen` GREEN, rendery porównane z makietami 08–11. **NOT TESTED**: prawdziwa biblioteka z dużą liczbą klipów, przeciąganie.

**2026-12-14 · APP-01.** [#247](https://github.com/9Erza/PlayTape/pull/247) (draft, czeka na odbiór właściciela): fundament A++ i nowy Start (dolny pas, panel sesji, pusta biblioteka, stany). `agent-check` GREEN, CodeScene OK, rendery porównane z makietami. **NOT TESTED**: gra, nagrywanie, widoczne okno.

**2026-12-14 · QP-09.** [#245](https://github.com/9Erza/PlayTape/pull/245): ciche testy i tour — źródłem pisku właściciela były klipy touru z `sine=440` odtwarzane przez embedded player; fixture ma teraz ciszę (`anullsrc`, test logiki pilnuje), `NativeVideoPlayer::set_test_mode` nie otwiera urządzenia audio, powiadomienia w trybie testowym są wyciszone w testach i tourze. Produkcyjny dźwięk bez zmian. `agent-check -TourOffscreen` GREEN. **NOT TESTED**: odbiór słuchowy właściciela.

**2026-12-14 · QP-04.** [#244](https://github.com/9Erza/PlayTape/pull/244): `ui_tour` Code Health 6,55 → 10,0 — kroki budowane per obszar (buildery `push_tour_*`), rozmiar/zapis kroku, hit-test geometrii i raport osobno; zakres renderów bez zmian (101 PNG). `agent-check -TourOffscreen` GREEN. **NOT TESTED**: tour z oknami.

**2026-12-14 · QP-07.** [#243](https://github.com/9Erza/PlayTape/pull/243): audyt bezpieczeństwa nagrań — wszystkie ścieżki usuwania idą przez Kosz/`recycle_bin_accepts()`; usunięta martwa gałąź trwałego usuwania w `delete_clip` (parametr `move_to_trash`), teraz API fizycznie nie umie usunąć na stałe. `agent-check` GREEN. **NOT TESTED**: dysk bez Kosza.

**2026-12-14 · QP-12.** [#242](https://github.com/9Erza/PlayTape/pull/242): dokumentacja po A+ — stara paleta w BACKLOG zastąpiona tokenami A+, werdykty UI-05…UI-15 (mapowanie po A+) w ROADMAP, osadzony odtwarzacz w ARCHITECTURE. Tylko dokumenty.

**2026-12-14 · QP-04.** [#241](https://github.com/9Erza/PlayTape/pull/241): `smart_clip_manager` Code Health 6,40 → 10,0 — refresh per dostawca (CS2/Dota/LoL) ze wspólnymi start/stop, jeden predykat dostawcy zdarzeń, status telemetrii dzielony na połączone/oczekujące; warunki i locki bez zmian. `agent-check -TourOffscreen` GREEN. **NOT TESTED**: prawdziwy mecz (DEC-9).

**2026-12-14 · QP-04.** [#240](https://github.com/9Erza/PlayTape/pull/240): `workspace_hotkeys` Code Health 6,89 → 10,0 — jeden callback nawigacji z indeksem w `data`, jeden helper demo zamiast pięciu kopii, ścieżka najnowszego nagrania wydzielona; identyfikatory skrótów bez zmian. Kompilacja też z `PLAYTAPE_DEV_TOOLS=ON`; `agent-check -TourOffscreen` GREEN. **NOT TESTED**: żywe hotkeye OBS.

**2026-12-14 · QP-02.** [#239](https://github.com/9Erza/PlayTape/pull/239): usunięty zweryfikowany martwy kod po A+ (−278 linii): 106 kluczy locale ×2 pliki, 3 martwe sygnały z połączeniami, 2 nieużywane klasy QSS, stałe `COLOR_*` IconHelpera, martwe akcesory wzorca testowego. Bez zmian zachowania; podejrzane seam-y (mock API diagnostyki, `seek_finished`, `data/playtape.png`) zostawione. `agent-check -TourOffscreen` GREEN. **NOT TESTED**: żywe okno.

**2026-12-14 · QP-08.** [#238](https://github.com/9Erza/PlayTape/pull/238): koniec pracy w tle bez ekranu — strona Smart Clips odświeża się 1 Hz tylko gdy jest widoczna (wcześniej skan Steam i rejestr co sekundę zawsze), timer statusu stoi w trybie Classic, odtwarzacz pauzuje przy minimalizacji, cache podglądów klipów wstrzymuje się przy minimalizacji. `agent-check -TourOffscreen` GREEN. **NOT TESTED**: żywe okno Classic/minimalizacja, pomiar CPU (wymaga właściciela).

**2026-12-14 · QP-04.** [#237](https://github.com/9Erza/PlayTape/pull/237): `clip_timeline_widget` Code Health 6,87 → 10,0 — malowanie, ładowanie paska klatek i przeciąganie podzielone na nazwane kroki; wspólne predykaty trafień uchwytów i jedno ładowanie klatek (cache i ekstrakcja), bez zmian wyglądu ani zachowania. `agent-check -TourOffscreen` GREEN, safeguard + analyze improved. **NOT TESTED**: żywe okno edytora.

**2026-12-14 · AP-08b.** [#236](https://github.com/9Erza/PlayTape/pull/236): audyt DPI/EN tourami offscreen (EN przez hook locale, DPI przez `QT_SCALE_FACTOR` z wymuszonymi rozmiarami) — bez ucięć w żadnym z trzech rozmiarów; raport końcowy programu A+ w `C:\PlayTapeDesign\ImplementationReview\RAPORT-KONCOWY.md`. `agent-check -TourOffscreen` GREEN. Program A+ (AP-01…AP-08b) zamknięty; PR-y #199/#200/#201 nadal otwarte do testów sprzętowych właściciela. **NOT TESTED**: okno na żywo, prawdziwe gry/sprzęt.

**2026-12-14 · AP-08a.** [#235](https://github.com/9Erza/PlayTape/pull/235): tour obejmuje 1024×640 (101 PNG); nagłówek przechwytywania zawęża się poniżej 1180px zamiast przelewać (pigułki ustępują, tytuł z tooltipem), suwaki odtwarzacza i kreatora mają stałe wysokości (puste sizeHint w platformie minimalnej). `agent-check -TourOffscreen` GREEN, rendery kompaktowe obejrzane. **NOT TESTED**: okno na żywo 1024×640, DPI/EN (AP-08b).

**2026-12-14 · AP-07c.** [#234](https://github.com/9Erza/PlayTape/pull/234): dialogi/menu/toasty/banery w języku A+ — dialog usuwania na klasach globalnych (czerwony primary pierwszy), menu na globalnych regułach QMenu, banery na klasach ptBanner*, mechaniczna podmiana starej palety we wszystkich dialogach. `agent-check -TourOffscreen` GREEN (UI STYLES 82→54), zrzuty dialogów obejrzane. **NOT TESTED**: dialogi w oknie na żywo, DPI.

**2026-12-13 · AP-07b.** [#233](https://github.com/9Erza/PlayTape/pull/233): kreator pierwszego uruchomienia w układzie mocków APW — szyna marki z logotypem i listą kroków, karty opcji audio, przyciski Dalej/Wstecz/Pomiń jak w mockach, globalny arkusz A+ zamiast inline. `agent-check -TourOffscreen` GREEN (74 PNG + wizard_1..4), rendery obejrzane. **NOT TESTED**: okno na żywo przy pierwszym uruchomieniu, DPI.

**2026-12-13 · AP-07a.** [#232](https://github.com/9Erza/PlayTape/pull/232): ustawienia w stylistyce A+ — tokenowa lista kategorii z kartą biblioteki (prawdziwy rozmiar indeksu, limit, folder), tła `@canvas@`, wszystkie inline style stron (nagrywanie/audio/aplikacja/Smart Clips) zamienione na klasy pt*. `agent-check -TourOffscreen` GREEN (74 PNG, UI STYLES 123→82), zrzuty obejrzane. **NOT TESTED**: zapis profilu OBS na żywo, DPI.

**2026-12-13 · AP-06c.** [#231](https://github.com/9Erza/PlayTape/pull/231): panel główny z sekcją integracji A+ (wykryte gry z katalogu i ręcznych oznaczeń, Smart Clips z dostawcami CS2/LoL/Dota2, lista „nigdy nie nagrywaj" z działającym usuwaniem, dzisiejsze zdarzenia Smart z indeksu klipów) oraz diagnostyka w kartach AP7b (sesja/enkoder, 5 domen z pigułkami stanu, eksport + kopiowanie podsumowania). `agent-check -TourOffscreen` GREEN (74 PNG, krok games-integrations), zrzuty obejrzane. **NOT TESTED**: wykrywanie gier na żywo, DPI.

**2026-12-13 · AP-06b.** [#230](https://github.com/9Erza/PlayTape/pull/230): Studio w układzie 3-kolumnowym mocka AP6 — sceny i źródła w lewej karcie (przycisk „+ Nowa scena" w karcie), duży podgląd w środku z podpisem sceny pod spodem, panel „Wybrane źródło" z kontrolkami warstw po prawej; pasek profilu zostaje na górze, banner o upstream pominięty. `agent-check -TourOffscreen` GREEN (72 PNG), zrzuty obejrzane. **NOT TESTED**: podgląd OBS na żywo, DPI, reflow kompaktowy (AP-08).

**2026-12-13 · AP-06a.** [#229](https://github.com/9Erza/PlayTape/pull/229): mikser audio jako osobna strona (zakładka Mixer, mock AP5) — karty kanałów Gra/Mikrofon/System z żywymi pikami i segmentowym miernikiem A+, timer metrów tylko na stronach Studio/Mikser; Studio odzyskuje wysokość podglądu. `agent-check -TourOffscreen` GREEN (72 PNG, krok mixer), zrzuty obejrzane. **NOT TESTED**: okno na żywo z prawdziwymi urządzeniami audio, DPI 125%/150%.

**2026-12-13 · AP-05b.** [#228](https://github.com/9Erza/PlayTape/pull/228): edytor klipów A+ — oś czasu na pełną szerokość podglądu i inspektora (mock AP4), paleta A+ i perforacja taśmy w malowaniu osi, przycisk momentu kluczowego Smart Clip w inspektorze, kroki touru `editor-exporting`/`editor-error` na istniejących hookach demo. `agent-check -TourOffscreen` GREEN (70 PNG), zrzuty obejrzane. **NOT TESTED**: okno na żywo z prawdziwymi nagraniami, DPI 125%/150%.

**2026-12-13 · AP-05a.** [#227](https://github.com/9Erza/PlayTape/pull/227): odtwarzacz A+ jako osadzony widok (zakładka Player) zamiast modalnego dialogu — ten sam `NativeVideoPlayer`, jeden pasek kontrolek, chipy metadanych, panel błędu odczytu, Share kopiuje plik. `agent-check -TourOffscreen` GREEN (66 PNG, kroki player/player-error), zrzuty obejrzane. **NOT TESTED**: okno na żywo, płynność/audio na sprzęcie.

**2026-12-13 · AP-04b.** [#226](https://github.com/9Erza/PlayTape/pull/226): widok listy biblioteki A+ — nowy `ClipListRowWidget` na tych samych sygnałach co karta, wspólny interfejs `ClipItemWidget` dla selekcji kart i wierszy, przełącznik siatka/lista w nagłówku, krok touru `clips-list`. `agent-check -TourOffscreen` GREEN, zrzuty obejrzane. **NOT TESTED**: okno na żywo, DPI.

**2026-12-13 · AP-04.** [#225](https://github.com/9Erza/PlayTape/pull/225): biblioteka A+ — style kart klipów z inline C++ do klas QSS (badge'e, checkbox zaznaczenia, ulubione przez właściwość `favorite`), karty fokusowalne z klawiatury (Enter/Space odtwarza, pierścień focus), siatka adaptacyjna zweryfikowana w tour (kolumny z `fit_grid`). `agent-check -TourOffscreen` GREEN, zrzuty obejrzane. **NOT TESTED**: okno na żywo, płynność przy 500 klipach na sprzęcie.

**2026-12-13 · AP-03.** [#224](https://github.com/9Erza/PlayTape/pull/224): panel główny A+ — hero ostatniego klipu (pełna szerokość, cap 300 px), panel sesji bez zdublowanych przycisków (nagłówek AP-02 jest jedynym mechanizmem), pasek ostatnich klipów z indeksu, kafelki Krótki klip/Oznacz moment/Edytuj ostatni klip na istniejących ścieżkach hotkeyów, banner/pin na klasach QSS. `agent-check -TourOffscreen` GREEN, zrzuty obejrzane. **NOT TESTED**: okno na żywo, akcje przechwytywania w grze.

**2026-12-13 · AP-02.** [#223](https://github.com/9Erza/PlayTape/pull/223): shell A+ — rail 76 px (ikona nad etykietą; Gry/Mikser/Diagnostyka jako skróty do istniejących widoków), nagłówek z jednym klastrem przechwytywania (pill bufora, Nagrywaj przez `HotkeyManager`, przełącznik bufora, Zapisz powtórkę), pille na klasach QSS. `agent-check -TourOffscreen` GREEN, zrzuty obejrzane. **NOT TESTED**: okno na żywo, start/stop nagrywania w grze.

**2026-12-13 · AP-01.** [#222](https://github.com/9Erza/PlayTape/pull/222): paleta A+ (`$ap-*`) w `workspace_theme` + sweep `playtape.qss` do tokenów (akcentStrong `#7A5CFF`, record `#FF4655`), kolory DWM okna, testy palety. `agent-check -TourOffscreen` GREEN, zrzuty obejrzane. **NOT TESTED**: okno na żywo, DPI 125/150%.

**2026-12-12 · UI-05 (część).** [#219](https://github.com/9Erza/PlayTape/pull/219): strona główna ma tytuł „Nagrywam ostatnie N s” i chipy ustawień; plakietka w nagłówku ukryta na tej stronie.
`agent-check.ps1 -TourOffscreen` GREEN, zrzuty obejrzane. **NOT TESTED**: okno na żywo.

**2026-12-12 · QA-29a.** [#218](https://github.com/9Erza/PlayTape/pull/218): strona główna (`games_view.cpp`) uporządkowana przed UI-05, bez zmian wyglądu.
`agent-check.ps1 -TourOffscreen` GREEN, zrzuty porównane.

**2026-12-12 · QA-28a.** [PR #217](https://github.com/9Erza/PlayTape/pull/217) (zmergowany decyzją właściciela, 🧪 czeka na test): usuwanie nie może już trwale skasować nagrania na dysku bez Kosza (automatyczne przycinanie i zapasowa ścieżka powłoki).
`agent-check.ps1` GREEN. **NOT TESTED**: dysk bez Kosza (pendrive).

**2026-12-12 · QA-27a.** [#216](https://github.com/9Erza/PlayTape/pull/216): raport diagnostyczny ma poprawny JSON, nie zostawia nazwiska z nazwy profilu Windows, nie obiecuje nieistniejącego `obs_current.log` i eksportuje się pod trudnymi nazwami.
`agent-check.ps1` GREEN. **NOT TESTED**: eksport z okna aplikacji.

**2026-12-12 · QA-26a.** [#215](https://github.com/9Erza/PlayTape/pull/215): ukryty mikser dźwięku nie jest już odświeżany co sekundę (wyliczanie urządzeń audio poza ekranem); odświeża się przy pokazaniu.
`agent-check.ps1 -TourOffscreen` GREEN. **NOT TESTED**: pomiar CPU, fizyczny mikrofon.

**2026-12-12 · QA-25a.** [#214](https://github.com/9Erza/PlayTape/pull/214): diagnostyka pokazuje prawdziwy enkoder, kanwę i limit bufora (wcześniej wartości na sztywno), karty są tłumaczone, a zapytania nie działają, gdy strony nie widać.
`agent-check.ps1 -TourOffscreen` GREEN. **NOT TESTED**: aktywny bufor na żywo.

**2026-12-12 · QA-24a.** [#213](https://github.com/9Erza/PlayTape/pull/213): usunięty martwy kod (funkcje bez żadnego wywołania, ok. 290 linii).
`agent-check.ps1 -TourOffscreen` GREEN.

**2026-12-12 · QA-23a.** [#212](https://github.com/9Erza/PlayTape/pull/212): dostawca zdarzeń LoL uporządkowany; spóźniona odpowiedź po zatrzymaniu nie wywołuje już zdarzeń ponownie.
`agent-check.ps1` GREEN. **NOT TESTED**: prawdziwy mecz.

**2026-12-12 · QA-22a.** [#211](https://github.com/9Erza/PlayTape/pull/211): naprawiony crash eksportu, gdy ffmpeg nie może się uruchomić (np. blokada antywirusa); `clip_export_service.cpp` rozbity.
`agent-check.ps1` GREEN (nowy test odtwarzał crash przed poprawką). **NOT TESTED**: eksport na żywo w aplikacji.

**2026-12-12 · QA-21a.** [#210](https://github.com/9Erza/PlayTape/pull/210): powiadomienia (dźwięki, toasty, dymki, ostrzeżenie o miejscu) uporządkowane bez zmian zachowania.
`agent-check.ps1 -TourOffscreen` GREEN. **NOT TESTED**: dźwięki i dymki na żywo.

**2026-12-12 · QA-20a.** [#209](https://github.com/9Erza/PlayTape/pull/209): czytnik JSON (dane z CS2, ffprobe, GitHuba) uproszczony, z nowymi testami błędnych danych.
`agent-check.ps1` GREEN. **NOT TESTED**: nic nie wymaga gry.

**2026-12-12 · QA-19a.** [#208](https://github.com/9Erza/PlayTape/pull/208): `encoder_manager.cpp` uproszczony, usunięty martwy generator profilu OBS.
`agent-check.ps1 -TourOffscreen` GREEN, wykrywanie enkoderów w logu bez zmian. **NOT TESTED**: karty NVIDIA i Intel.

**2026-12-12 · QA-18a.** [#207](https://github.com/9Erza/PlayTape/pull/207): `plugin_main.cpp` — start interfejsu rozbity na małe funkcje, bez zmian zachowania.
`agent-check.ps1 -TourOffscreen` GREEN. **NOT TESTED**: okno odzyskiwania po nieudanym starcie.

**2026-12-12 · QA-17a.** [#206](https://github.com/9Erza/PlayTape/pull/206): `recording_profile.cpp` rozbity (zapis ustawień do profilu OBS, wykrywanie monitorów osobno).
`agent-check.ps1 -TourOffscreen` GREEN. **NOT TESTED**: kilka monitorów na żywo.

**2026-12-12 · L-14.** [#205](https://github.com/9Erza/PlayTape/pull/205): Diagnostyka nie pokazuje już „0.0 GB” i ostrzeżenia, gdy folder klipów jeszcze nie istnieje
(mierzony jest najbliższy istniejący folder; test). `agent-check.ps1` GREEN.

**2026-12-12 · QA-16a.** [#204](https://github.com/9Erza/PlayTape/pull/204): usunięty martwy `update_manager` (własny manifest, SHA-256, ukryty wybór kanału po REL-04b);
sprawdzanie aktualizacji działa jak dotąd. `agent-check.ps1 -TourOffscreen` GREEN.

**2026-12-12 · QA-15a.** [PR #203](https://github.com/9Erza/PlayTape/pull/203): `game_profile_manager.cpp` 6,01 → 9,68 (zapis i dopasowanie profili w osobnych plikach).
Naprawiony use-after-free przy rozpoznaniu gry przeniesionej do innego folderu (test regresji). `agent-check.ps1` GREEN.

**2026-12-12 · DOC-02.** [PR #202](https://github.com/9Erza/PlayTape/pull/202): Porządek w dokumentacji i instrukcjach agentów: `AGENTS.md` jedynym źródłem (bez `CLAUDE.md`), zamknięte karty, raporty i archiwum usunięte (historia w Git), wydanie opisane w `release/RELEASE.md`. Tylko dokumenty.


**2026-12-11 · QA-13a.** [PR #198](https://github.com/9Erza/PlayTape/pull/198): `clip_index_manager.cpp` (CodeScene 4,44 → 9,68) rozbity na skan/probe, miniatury, sprzątanie i Kosz; `register_smart_clip` przyjmuje `SmartClipEvent`. Testy 0 failures, zachowanie bez zmian (2 drobne poprawki współbieżności). **NOT TESTED:** Kosz i skan na realnej bibliotece.

**2026-12-11 · QA-12a.** [PR #197](https://github.com/9Erza/PlayTape/pull/197): `clip_editor_widget.cpp` (CodeScene 5,28 → 10,0) rozbity na budowanie UI i eksport; skróty klawiszowe do `logic/editor_keys` z testami (Linux CI). Testy `test-playtape-core` 0 failures, zrzut Edytor bez zmian poza czasem klipu. **NOT TESTED:** skróty i eksport na żywo.

**2026-12-11 · QA-11a.** [PR #196](https://github.com/9Erza/PlayTape/pull/196): `clip_library_widget.cpp` (CodeScene 5,19 → 10,0) rozbity na budowanie UI, siatkę, zaznaczenie/akcje zbiorcze i helpery dema; bez zmiany zachowania. Wycieczka offscreen: zrzuty Klipy identyczne poza czasami klipów. **NOT TESTED:** duża biblioteka na żywo.

**2026-12-11 · QA-10a.** [PR #195](https://github.com/9Erza/PlayTape/pull/195): `native_video_player.cpp` (CodeScene 4,06 → 9,68) rozbity na `_open.cpp` (otwieranie pliku/dekodera/audio) i `_pipeline.cpp` (wątek dekodujący, seek, kolejki); bez zmiany zachowania. Nowy test na klipie generowanym w teście; `--video-player-only` 0 failures. **NOT TESTED:** realne audio, dekodowanie D3D11, długie klipy.

**2026-12-11 · QA-09b.** `recording_page.cpp` 3,28 → 9,24: `apply_draft`, `load_from_profile`, `on_display_changed`, `apply_quick_preset` rozbite (pliki `_load`, `_apply`), czysta logika rozdzielczości w `logic/resolution_choice` + testy, etykiety rozdzielczości w locale. Zrzuty identyczne. **NOT TESTED**: zapis ustawień przy aktywnym buforze, zmiana monitora.

**2026-12-11 · QA-09a.** `recording_page.cpp` podzielony na `_build` i `_folder`, konstruktor 358 linii → małe funkcje, limit inline-stylów 184 → 171. Zrzuty strony Nagrywanie identyczne. **NOT TESTED**: wybór folderu i zapis z oknem.

**2026-12-11 · QA-08i.** `playtape_workspace.cpp` 10,0 (start: 2,15): `initialize`/`teardown` rozbite, `should_start_hidden` przyjmuje `StartVisibility`. `agent-check -TourOffscreen` GREEN. **NOT TESTED**: faktyczny start do tray i zamknięcie aplikacji.

**2026-12-11 · QA-08h.** Powiadomienia/banery w `workspace_notifications.cpp`; `eventFilter`, `show_output_error`, `on_toggle_replay_clicked`, `on_notification_clicked` poniżej progu cc; `UiStateSnapshot` zamiast 9 argumentów; usunięte 4 martwe klucze lokalizacji. `agent-check -TourOffscreen` GREEN. **NOT TESTED**: przeciąganie okna za nagłówek, start repleya z oknem.

**2026-12-11 · QA-08g.** Cztery główne widoki (gry, klipy, Studio, Ustawienia) w `workspace_views.cpp` (10,0); `setup_settings_view` (142 linie) rozbite na strony; `playtape_workspace.cpp` 4,97 → 6,80, 969 linii. `agent-check -TourOffscreen` GREEN. **NOT TESTED**: z oknem.

**2026-12-11 · QA-08f.** Konstrukcja powłoki (szyna, nagłówek, banery, skróty) w `workspace_chrome.cpp`: `setup_ui/header/nav_rail` poniżej 70 linii, wspólne `open_newest_recording_in_editor` zamiast dwóch kopii. `agent-check -TourOffscreen` GREEN. **NOT TESTED**: z oknem.

**2026-12-11 · QA-08e.** Sceny i źródła Studio w `workspace_scenes.cpp` (10,0): `refresh_sources_list` cc 15 → rozbity, wspólne `change_selected_item` i `call_scene_action` zamiast 4 + 3 kopii; `playtape_workspace.cpp` 4,03 → 4,97. `agent-check -TourOffscreen` GREEN. **NOT TESTED**: edycja scen z oknem OBS.

**2026-12-11 · QA-08d.** Nawigacja i podgląd Studio w `workspace_navigation.cpp`: `switch_tab` (cc 18) i `set_preview_display_enabled` (cc 21) rozbite na krótkie kroki; zachowanie bez zmian. `agent-check -TourOffscreen` GREEN. **NOT TESTED**: podgląd OBS na żywo.

**2026-12-11 · QA-08c.** Pigułki stanu (gra, obraz, replay) w nowym `workspace_status.cpp`: `update_capture_status_ui` cc 25 → niskie, wygląd z tablic/predykatów; zapadka stylów inline 197 → 192. `agent-check -TourOffscreen` GREEN. **NOT TESTED**: z grą.

**2026-12-11 · QA-08b.** `set_playtape_mode` (cc 43) rozbite na `enter/leave_playtape_mode` i krótkie metody w nowym `workspace_mode.cpp` (kanwa OBS, okno hosta, ukrywanie docków/menu). `agent-check -TourOffscreen` GREEN. **NOT TESTED**: przełączanie trybu na żywo z oknem.

**2026-12-11 · QA-08a.** `PlayTapeWorkspace::initialize` (cc 97, 320 linii) rozbite na krótkie metody w nowym `workspace_startup.cpp` (sygnały ekranów, trayu, instancji, powiadomień; flagi automatyzacji tabelarycznie); kolejność inicjalizacji bez zmian. `agent-check -TourOffscreen` GREEN, kompilacja z `PLAYTAPE_DEV_TOOLS` OK. **NOT TESTED**: start z oknem (zasada „gram”).

**2026-12-11 · UI-03a.** Mikser audio ma klasy QSS zamiast 43 stylów inline (`set_pt_class`, tokeny w `playtape.qss`); `check-ui-styles.py` + `ui-styles-limits.json`
w `agent-check` pilnują, by liczba stylów inline tylko malała (197). `agent-check -TourOffscreen` GREEN, zrzuty miksera bez różnic. Postęp: [`CODEHEALTH_PROGRESS.md`](CODEHEALTH_PROGRESS.md).

**2026-12-11 · QA-06.** [PR #182](https://github.com/9Erza/PlayTape/pull/182): eksport diagnostyki ładuje moduły Windows PowerShell niezależnie od `PSModulePath`; apostrof w ścieżce
nie psuje polecenia. Test, `agent-check` GREEN, test także z `pwsh` pod bash. Klik w żywym oknie: **NOT TESTED**.

**2026-12-11 · QA-02.** audyt CodeScene (baza w [`CODEHEALTH_PROGRESS.md`](CODEHEALTH_PROGRESS.md)): przegląd CodeScene kodu autorskiego, karty QA-06…08.
Tylko dokumentacja.

**2026-12-11 · QA-05.** Katalog gier: skan Steam i dopasowanie gry rozbite na małe funkcje (Code Health 5,4 → 8,2); folder gry nie łapie już
sąsiedniego katalogu o tym samym początku nazwy. `agent-check` GREEN. Wykrywanie na prawdziwych bibliotekach: **NOT TESTED**.

**2026-12-11 · QA-04.** Biblioteka: filtr „Dziś/Wczoraj/7/30 dni” liczy dni kalendarzowe jak nagłówki grup (wcześniej okna 24 h). `get_filtered_clips`
rozbite na predykaty (cc 46 → 10). Test granic o północy, `agent-check` GREEN. Żywe okno: **NOT TESTED**.

**2026-12-11 · QA-03.** Audyt CodeScene: parser i formatter skrótów jako tabele zamiast łańcucha `if` (Code Health 5,8 → 7,6), zachowanie bez zmian,
nowe testy aliasów i błędnych wpisów. `agent-check` GREEN. Skróty w grze: **NOT TESTED**.

**2026-12-11 · QA-01.** `AGENTS.md`: obowiązkowe bramy CodeScene CodeHealth (przed zmianą, po zmianie, przed commitem i PR), bez
refaktoryzacji upstreamu dla metryk. `verify_installation` 6/6. Tylko dokumentacja.

**2026-12-11 · REL-17 (dokumenty).** Notatki PL/EN, odbiór w 15 minut i lista brakujących źródeł zależności
odświeżone. Instalator i portable **niezbudowane**: brak Inno Setup 6 i archiwum OBS 33.0.1; instalator nie był
uruchamiany. Odbiór: **NOT TESTED**.

**2026-12-11 · REL-01.** PR #174: właściciel potwierdził, że repo ma być publiczne; dokumenty i brama poprawione. Przejrzane gałęzie, opisy PR i zrzuty:
tokenów ani kluczy nie znaleziono; w historii są e-mail autora commitów i ścieżki `C:\Users\…`. Otwarte: źródła gotowych zależności, link do źródeł przy instalatorze.

**2026-12-11 · UX-29.** PR #173: na stronie głównej przy działającym buforze przycisk „Studio” ma osobny rząd, napisy nie są już ucięte przy 1280×720.
`agent-check -TourOffscreen` GREEN, zrzuty obejrzane. Okno węższe niż 1280: **NOT TESTED**.

**2026-12-11 · UI-04.** PR #172: Smart Clips jako funkcja eksperymentalna (DEC-9): ostrzeżenie i zgoda `smart_clips_experimental_ack`; bez niej nic nie nasłuchuje,
filtr i linia na stronie głównej wyszarzone, stare włączenie wyłączane z jednorazowym komunikatem; usunięte zdanie „bezpieczne dla anticheatów”.
`agent-check -TourOffscreen` GREEN, 60 PNG (w tym okno potwierdzenia i komunikat migracji). Kliknięcie w żywym oknie: **NOT TESTED**.

**2026-12-11 · UX-28.** PR #171: plakietka w Ustawienia → Nagrywanie pokazuje enkoder z profilu OBS (jak strona główna); przy programowym
enkoderze osobny przycisk „Dostępny … — użyj” zmienia tylko enkoder. `agent-check -TourOffscreen` GREEN, zrzuty obejrzane. Kliknięcie przycisku na żywym profilu: **NOT TESTED**.

**2026-12-10 · UI-02.** [PR #170](https://github.com/9Erza/PlayTape/pull/170): tour z przykładowymi danymi: 10 klipów ffmpeg w `%TEMP%\PlayTape-ui-tour-<pid>`
(własny indeks, usuwany przy zamknięciu), nowe kroki „bufor działa” i „gra wykryta” (stan wstrzyknięty), edytor z klipem,
galeria `scratch\ui-tour\index.html`. `agent-check -TourOffscreen` GREEN, 55 PNG, testy logiki i Test 17. Okna: **NOT TESTED** (bez `-Tour`).

**2026-12-10 · DEC-9.** [PR #169](https://github.com/9Erza/PlayTape/pull/169): decyzja właściciela: Smart Clips zostają widoczne, ale wyszarzone
jako funkcja eksperymentalna, włączana w ustawieniach po ostrzeżeniu. Karta UI-04 przepisana. Tylko dokumentacja.

**2026-12-10 · Plan UI.** [PR #168](https://github.com/9Erza/PlayTape/pull/168): nowy „Plan UI 2026-12” (15 kart UI-02…UI-15, UX-28, DEC-9)
z przeglądu zrzutów touru; poprzedni plan zamknięty. Tylko dokumentacja.

**2026-12-10 · DEV-05.** [PR #167](https://github.com/9Erza/PlayTape/pull/167): tour nie otwiera już okien Właściwości/Filtry z OBS (ich rodzicem było
ukryte okno OBS, nie dostawały atrybutu „poza ekranem”, a zrzut i tak się nie udawał). Zostały zrzuty okien PlayTape.
`agent-check.ps1 -TourOffscreen` GREEN, 50 PNG, bez ostrzeżeń o oknach źródeł. Pełny `-Tour`: **NOT TESTED**.

**2026-12-10 · DEV-07.** [PR #166](https://github.com/9Erza/PlayTape/pull/166): ostrzeżenie C4129 w testach logiki pochodziło z `#cond` w `PT_CHECK`
(stary preprocesor MSVC w osobnym buildzie logiki); asercje liczyły się dobrze. `test-playtape-logic` ma teraz `/Zc:preprocessor`
i `/we4129`, jak pełny build OBS. Czysty build logiki bez ostrzeżeń, `agent-check.ps1` GREEN.

**2026-12-10 · SC-08.** [PR #165](https://github.com/9Erza/PlayTape/pull/165): Smart Clips dla Dota 2 przez GSI. Ten sam lokalny serwer, port i token
co CS2 (payload z appid 570 trafia do Dota 2), zabójstwo / multi-kill (okno 18 s) / śmierć, reguła multi-kill domyślnie włączona,
cfg tylko na żądanie z ustawień. Testy logiki i integracyjny (folder `ąćęłńóśźż`), `agent-check.ps1 -TourOffscreen` GREEN.
Prawdziwa Dota 2 (wymaga `-gamestateintegration`): **NOT TESTED**. Nowa karta DEV-07.

**2026-12-10 · L-13.** [PR #164](https://github.com/9Erza/PlayTape/pull/164): sprawdzenie miejsca po zapisie klipu bierze ścieżkę UTF-8 przez `to_path`
(wcześniej folder z polskimi znakami po cichu pomijało), a klik w dymek „Mało miejsca na dysku” otwiera folder nagrań zamiast
celu poprzedniego powiadomienia. Test z folderem `ąćęłńóśźż`, `agent-check.ps1` GREEN. Dymek na żywo: **NOT TESTED**.

**2026-12-10 · PERF-04.** [PR #163](https://github.com/9Erza/PlayTape/pull/163): zminimalizowane okno (bez chowania do zasobnika) zatrzymuje
timer statusu 1 Hz, mierniki audio i podgląd OBS; po przywróceniu wracają (podgląd tylko, jeśli był włączony). Sterowane
zdarzeniem `WindowStateChange`, bez odpytywania. Test widgetu i `agent-check.ps1 -TourOffscreen` GREEN.
Pomiar `measure-idle.ps1` przy zminimalizowanym oknie i minimalizacja na żywo: **NOT TESTED**.

**2026-12-10 · A-02b.** [PR #162](https://github.com/9Erza/PlayTape/pull/162): logika po zapisie klipu (nazwa i folder gry, rejestracja,
znacznik, krótki klip, limit biblioteki, powiadomienie, dysk) jest w `core/clip_save_pipeline`; workspace pokazuje baner.
Skróty OBS i kreator w osobnych plikach, workspace 2 975 linii. Test potoku (ścieżka `ąćęłńóśźż`, ffprobe 1 s → 18 ms)
i `agent-check.ps1 -TourOffscreen` GREEN. Zapis w grze, skróty i kreator na żywo: **NOT TESTED**.

**2026-12-10 · DEV-06.** [PR #161](https://github.com/9Erza/PlayTape/pull/161): bez `cmake` w PATH `agent-check.ps1` nic nie budował,
uruchamiał stare testy i pisał GREEN. Teraz bierze `cmake` z Visual Studio (vswhere), bez niego jest RED, a każdy krok
budowania testów i logiki musi się udać. Ujawniony błąd MSVC w `logic/tests/test_parsers.cpp` (T-09) poprawiony; GREEN.

**2026-12-10 · DEV-04.** [PR #160](https://github.com/9Erza/PlayTape/pull/160): `agent-check.ps1 -TourOffscreen`: tour bez okien (Qt `minimal:enable_fonts`), bez wykrywania gier
i bez natywnego okna błędu. GREEN, 50 PNG, 0 widocznych okien (EnumWindows). Podgląd OBS i geometria: `SKIPPED`;
pełny `-Tour` po zmianie **NOT TESTED**. Nowa karta DEV-05.

**2026-12-10 · T-09.** [PR #159](https://github.com/9Erza/PlayTape/pull/159): parsery żądania GSI, danych CS2, wyjścia `ffprobe` i GitHub Releases są
w `playtape-logic` z testami brzegowymi; `core/` ich używa. `agent-check.ps1` i CI z sanitizerami PASS.
libFuzzer, prawdziwy CS2 i GitHub: **NOT TESTED**.

**2026-12-10 · R-08.** [PR #158](https://github.com/9Erza/PlayTape/pull/158): przy starcie sesji gry jeden toast (lub dymek z zasobnika), gdy na dysku
jest mniej niż bitrate × długość bufora × 3 (min. 250 MB). Nowa karta L-13. `agent-check.ps1` GREEN.
Toast w grze: **NOT TESTED**.

**2026-12-10 · DOC-01.** [PR #157](https://github.com/9Erza/PlayTape/pull/157): `STATUS.md` skrócony do stanu
i dziennika miesiąca, `ROADMAP.md` bez zrobionej listy „Next up”
i bez zamkniętych etapów M6–M12 (numeracja poprawiona), nowa mapa kodu
w `ARCHITECTURE.md`, krótszy `AGENTS.md`. Tylko dokumenty; linki sprawdzone skryptem.

**2026-12-10 · BUILD-01.** [PR #156](https://github.com/9Erza/PlayTape/pull/156): świeży `cmake --preset windows-x64`
buduje się na MSVC 19.52 bez ręcznej flagi: `/wd4244` tylko dla `libobs/obs-properties.c` (w głównym
`CMakeLists.txt`, `libobs` bez zmian). Pełny build w nowym katalogu: 0 błędów, 0 ostrzeżeń. Aplikacja: **NOT RUN**.

**2026-12-10 · PERF-03.** [PR #155](https://github.com/9Erza/PlayTape/pull/155): klip po zapisie trafia do biblioteki
od razu, `ffprobe` działa w tle (jeden także dla Smart Clips); znacznik, krótki klip i metadane uzupełniają się
po analizie, limit biblioteki przenosi pliki do Kosza na osobnym wątku. Test z fałszywym `ffprobe` (2 s):
rejestracja 25 ms. Build i testy PASS. Zapis w grze: **NOT TESTED**.

**2026-12-10 · DEV-03 / L-12.** [PR #153](https://github.com/9Erza/PlayTape/pull/153), [#154](https://github.com/9Erza/PlayTape/pull/154):
`agent-check.ps1` działa w niskim priorytecie, zatrzymuje tylko PlayTape z `build_x64`, `-Tour` wymaga
`-AllowWindows`. Ścieżki z polskimi znakami przy zapisie klipu i w katalogach Steam/Epic idą przez `to_path`
(test w `test_game_discovery.cpp`). Build i testy PASS; aplikacja **NOT RUN**.

**2026-12-10 · GIT-01.** [PR #151](https://github.com/9Erza/PlayTape/pull/151): wydanie `0.20.0-alpha.1`
(zawiera #142–#150) scalone do `main`, bez tagu i GitHub Release. Pełny build, `test-playtape-core`, logika
i locale PASS. Aplikacja i `-Tour`: **NOT RUN**.

**2026-12-10 · Audyt + T-08.** [PR #152](https://github.com/9Erza/PlayTape/pull/152): audyt 2026-12-10
i „Plan 2026-12” w `ROADMAP.md`; CI ma drugi job z `-Werror` i sanitizerami. Logika PASS (g++, clang++,
ASan/UBSan), locale PASS.

## Historia wersji

| Wersja | Data | Zawartość |
|---|---|---|
| 0.20.0-alpha.1 | 2026-11-29 | REL-09..17: kandydat alfy; publikacja NO-GO (odbiór na czystym Windows, REL-01, REL-02), [materiały](release/RELEASE.md) |
| 0.19.0 | 2026-11-28 | REL-08: lokalne paczki portable i instalator ([PR #83](https://github.com/9Erza/PlayTape/pull/83)) |
| 0.15–0.18 | 2026-11-13/14 | Silnik nagrywania, profile kodowania, redesign UI, stabilność, profile per gra |
| 0.10–0.14 | 2026-11-13 | Instalator, diagnostyka, aktualizacje, Smart Clips |
| < 0.10 | 2026-11-11/12 | Fundament, wykrywanie gier, replay, workspace, audio, klipy, tray |
