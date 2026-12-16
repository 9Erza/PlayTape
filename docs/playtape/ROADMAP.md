# PlayTape — Roadmapa

Kolejność i stan zadań. Karty z kryteriami akceptacji: [`BACKLOG.md`](BACKLOG.md).

## Cel produktu

Lekka alternatywa dla ShadowPlay/Medal na Windows 11 dla graczy i twórców klipów: bufor powtórek startujący sam
z grą (bez grania nie działa), zapis klipu jednym skrótem, biblioteka i szybkie przycinanie/udostępnianie. Natywne
UI (Qt, bez Electron), silnik OBS/libobs i enkodery sprzętowe, PL i EN, wszystko lokalnie: bez kont, chmury
i telemetrii, z zerowym narzutem w idle. Streaming nie dominuje interfejsu. Funkcje lokalne są darmowe i bez
sztucznych ograniczeń; bez monetyzacji i płatnych funkcji (decyzja właściciela 2026-12-15).

## Plan UI 2026-12 (priorytet: przyjemny, dopracowany interfejs)

Kierunek właściciela (2026-12-10): dopracowanie interfejsu; Smart Clips nie są używane ani testowane.
Zasady projektu: [`BACKLOG.md`](BACKLOG.md) → „Plan UI”. Każdą zmianę UI sprawdza `agent-check.ps1 -TourOffscreen`
i obejrzenie `scratch\ui-tour\*.png` (1280×720 i 1920×1080); czego tour nie pokazuje → PR z **UI NOT VERIFIED**, bez scalania.

**Stan po programie A+ (audyt QP-11, 2026-12-14):** tabela A+ niżej zastąpiła kierunek wizualny tego planu;
nie implementuje się kart od nowa wg starych koncepcji. Werdykty: UI-05/06/07/08/09 — częściowo (A+ zrobione,
resztówki w kartach `BACKLOG.md`); UI-10 — zastąpione rysowanym `IconHelper` (bez SVG/Lucide; glify
w części przycisków zostały); UI-11 — nadal potrzebne w całości; UI-12 — częściowo zastąpione przez AP-07b
(szyna kroków zamiast kropek; brak ilustracji kroków i kroku „naciśnij teraz F8”); UI-13 — częściowo
(audyt DPI AP-08b zrobiony; min. 12 px, kontrast ≥4,5:1 i Tab-order zostają); UI-14 — częściowo +
decyzja właściciela o klikalnym toaście nad grą; UI-15 (Mica) — nadal potrzebne, odbiór na żywym Windows 11.

| # | Stan | ID | Zadanie | Prio | Rozm. | Gdzie | Zależy od |
|---|---|---|---|---|---|---|---|
| 1 | ✅ [#170](https://github.com/9Erza/PlayTape/pull/170) | UI-02 | Tour z przykładowymi danymi (klipy z miniaturami, działający bufor, wykryta gra) + galeria `index.html` | P0 | M | Windows | — |
| 2 | 🧪 [#171](https://github.com/9Erza/PlayTape/pull/171) | UX-28 | Ustawienia pokazują „najlepszy dostępny” enkoder zamiast używanego (strona główna: x264, ustawienia: AMF) | P1 | S | Windows | — |
| — | 🧪 [#173](https://github.com/9Erza/PlayTape/pull/173) | UX-29 | Ucięte przyciski na stronie głównej przy 1280×720 w stanie „bufor działa” | P1 | S | Windows | — |
| 3 | ✅ [#183](https://github.com/9Erza/PlayTape/pull/183) | UI-03a | Tokeny projektu w `playtape.qss` + skrypt liczący style inline i kolory (zapadka jak `check-ui-literals`) | P0 | M | Windows | UI-02 |
| 4 | 🧪 [#172](https://github.com/9Erza/PlayTape/pull/172) | UI-04 | Smart Clips jako funkcja eksperymentalna: widoczne, wyszarzone, włączane w ustawieniach z ostrzeżeniem (DEC-9) | P1 | S | Windows | — |
| 5 | ⬜ (część: [#219](https://github.com/9Erza/PlayTape/pull/219)) | UI-05 | Strona główna: żywy stan bufora, ostatni klip z miniaturą, chipy zamiast tekstu, układ na 1920×1080 | P1 | M | Windows | UI-03a |
| 6 | ⬜ | UI-06 | Biblioteka: duże miniatury, grupy „Dziś/Wczoraj”, pasek akcji tylko przy zaznaczaniu, prostsze filtry | P1 | L | Windows | UI-02, UI-03a |
| 7 | ⬜ | UI-07 | Odtwarzacz i edytor: skróty klawiszowe, pasek miniatur na osi, gotowe presety eksportu, pusty stan z ostatnimi klipami | P1 | L | Windows | UI-06 |
| 8 | ⬜ | UI-08 | Ustawienia: polskie nagłówki (bez Title Case), sekcje „Zaawansowane”, pasek Zastosuj tylko przy zmianach | P2 | M | Windows | UI-03a |
| 9 | ⬜ | UI-09 | Studio: jeden placeholder podglądu, mikser bez pustej przestrzeni, uporządkowany pasek profilu | P2 | M | Windows | UI-03a |
| 10 | ⬜ | UI-10 | Jeden zestaw ikon SVG (zamiast glifów Unicode), kolor z motywu | P2 | M | Windows | UI-03a |
| 11 | ⬜ | UI-11 | Ruch: przejścia stron, stany hover/pressed, licznik bufora; „ogranicz animacje” z Windows; zero animacji w tle | P2 | M | Windows | UI-05 |
| 12 | ⬜ | UI-12 | Kreator pierwszego uruchomienia: ilustracje kroków, kropki postępu, krok „sprawdź skrót teraz” | P3 | S | Windows | UI-10 |
| 13 | ⬜ | UI-13 | Skala i dostępność: tour w 125/150% DPI, min. 12 px, kontrast AA, widoczny fokus i kolejność Tab | P2 | M | Windows | UI-03a |
| 14 | ⬜ | UI-14 | Powiadomienie po zapisie klipu: miniatura + „Otwórz / Przytnij”, spójne z resztą UI | P3 | S | Windows | UI-10 |
| 15 | ⬜ | UI-15 | Windows 11: tło Mica w pasku bocznym i oknach dialogowych (z wyłączeniem przy przezroczystości off) | P3 | S | Windows | UI-03a |

Kolejność ma sens: najpierw **widzieć** (UI-02) i **mieć jeden styl** (UI-03a), potem ekrany od najczęściej
używanych (strona główna, biblioteka, edytor), na końcu szlif (ikony, ruch, kreator).

## A+ Premium — wdrożenie (decyzja właściciela 2026-12-13)

Kierunek wizualny A+ (`PlayTape.pen`, strona „A+ · Premium Gaming Capture”; eksporty `Export/APlus`).
Etapy jako osobne PR-y; każdy z tour offscreen, obejrzeniem zrzutów i bramkami CodeScene.

| Stan | ID | Etap |
|---|---|---|
| ✅ [#222](https://github.com/9Erza/PlayTape/pull/222) | AP-01 | Motyw: paleta A+ (`$ap-*`) w `workspace_theme` + sweep QSS do tokenów |
| ✅ [#223](https://github.com/9Erza/PlayTape/pull/223) | AP-02 | Shell: rail 76 px + nagłówek z jednym mechanizmem przechwytywania |
| ✅ [#224](https://github.com/9Erza/PlayTape/pull/224) | AP-03 | Panel główny (baner ostatniego klipu, stany bufora/gry/błędu) |
| ✅ [#225](https://github.com/9Erza/PlayTape/pull/225) | AP-04 | Biblioteka: siatka adaptacyjna + style/focus kart klipów |
| ✅ [#226](https://github.com/9Erza/PlayTape/pull/226) | AP-04b | Biblioteka: widok listy (tabela w stylistyce A+) |
| ✅ [#227](https://github.com/9Erza/PlayTape/pull/227) | AP-05a | Odtwarzacz: osadzony widok A+ zamiast dialogu (stany play/pauza/błąd) |
| ✅ [#228](https://github.com/9Erza/PlayTape/pull/228) | AP-05b | Edytor klipów: oś pełnej szerokości z kadrami/perforacją, marker Smart Clip, stany eksportu |
| ✅ [#229](https://github.com/9Erza/PlayTape/pull/229) | AP-06a | Mikser: osobna strona z kartami kanałów (mock AP5), segmentowy miernik |
| ✅ [#230](https://github.com/9Erza/PlayTape/pull/230) | AP-06b | Studio: układ 3-kolumnowy (mock AP6) — sceny/źródła, podgląd, właściwości |
| ✅ [#231](https://github.com/9Erza/PlayTape/pull/231) | AP-06c | Gry/Smart Clips i Diagnostyka w kompozycji A+ (mocki AP7/AP7b) |
| ✅ [#232](https://github.com/9Erza/PlayTape/pull/232) | AP-07a | Ustawienia: powłoka A+ z kartą biblioteki, strony tokenizowane (mock AP8) |
| ✅ [#233](https://github.com/9Erza/PlayTape/pull/233) | AP-07b | Kreator pierwszego uruchomienia w stylistyce A+ (mocki APW) |
| ✅ [#234](https://github.com/9Erza/PlayTape/pull/234) | AP-07c | Dialogi, menu kontekstowe, toasty i banery w języku A+ (mock AP10) |
| ✅ [#235](https://github.com/9Erza/PlayTape/pull/235) | AP-08a | Kompakt 1024×640: rozmiar touru, zwężany nagłówek, wysokości suwaków |
| ✅ [#236](https://github.com/9Erza/PlayTape/pull/236) | AP-08b | Audyt DPI 125%/150% i EN (tour offscreen) + raport końcowy |

## A++ Sonnet — wdrożenie (decyzja właściciela 2026-12-14)

Docelowy kierunek wizualny (`PlayTape.pen`, strona „A++ · Sonnet Premium Gaming Capture”; eksporty i
`SPECYFIKACJA-QT.md` w `C:\PlayTapeDesign\Export\Sonnet-APlusPlus`). Zastępuje A+. Bramka: porównanie renderów Qt
z makietami i akceptacja właściciela; do tego czasu **nie scalać**.

| Stan | ID | Etap |
|---|---|---|
| ✅ | APP-01 | Fundament: tokeny, nawigacja, pasek tytułu, dolny pas przechwytywania, Start (z materiałami, pusty, stany) |
| 🧪 | APP-02 | Czcionki Red Hat w aplikacji i biblioteka A++ (narzędzia, karty, lista, stan pusty, menu) |
| 🧪 | APP-03 | Odtwarzacz i edytor A++ |
| 🧪 | APP-04 | Studio i mikser A++ |
| 🧪 | APP-05 | Ustawienia, Gry, kreator, dialogi i powiadomienia A++ |
| 🧪 | APP-05c | Ustawienia w oknie 960×540 i przy 150% bez przycinania, test zachowania layoutu |

## Refaktoryzacja CodeHealth

Stan, kolejka i wyniki: [`CODEHEALTH_PROGRESS.md`](CODEHEALTH_PROGRESS.md). PR #199, #200, #201 zmergowane po teście w ETS2 (2026-12-15).

## Pozostałe otwarte

| Stan | ID | Zadanie | Prio | Rozm. | Zależy od |
|---|---|---|---|---|---|
| 🧪 | REL-22 | Pierwszy start po instalacji bez okna: okno „Uruchamianie…”; zostaje czysta instalacja i start w grze | P0 | S | Windows |
| ✅ [#265](https://github.com/9Erza/PlayTape/pull/265) | DEV-08 | `--portable` pisze diagnostykę do `%APPDATA%` | P2 | S | — |
| 🧪 | CAP-01 | Natywne przechwytywanie bez wstrzykiwania: Game Capture usunięte, enkoder sprzętowy, mniejsze uprawnienia | P0 | L | Windows |
| ⬜ | CAP-02 | Pomiary przechwytywania: reszta (1% low, prawdziwa gra, inne rozdzielczości i GPU) | P2 | M | Windows |
| ⬜ | PRIV-01 | Bez sieci przy starcie (`rtmp-services`) | P1 | S | — |
| ⬜ | AUD-01 | Audyt: lokalne wejścia | P2 | L | — |
| ⬜ | AUD-02 | Audyt: narzędzia wydania | P2 | M | — |
| ⬜ | AUD-03 | Audyt: testy | P2 | M | — |
| ⬜ | AUD-04 | Audyt: poprawność i odporność | P2 | L | — |
| ⬜ | DEV-05 | Limit czasu `-TourOffscreen` | P3 | S | — |
| ⬜ 👤 | M6-T | Świeży build z czystego klonu + test ręczny wg `MANUAL_TEST_CHECKLIST.md` | — | — | — |
| 🧪 | P-01 | Pomiar wpływu na FPS (`scripts/measure-fps.ps1`): menu ETS2 zmierzone, jazda w grze **NOT TESTED** | P1 | — | — |
| ⬜ 👤 | UX-23 | Pełna ścieżka od gry do klipu i pomiary w prawdziwym środowisku | P1 | M | — |
| ⬜ | UX-24 | Paczki i podstrona po odbiorze UI | P2 | M | UX-23 |
| ⬜ | WIN-02 | Odbiór startu okna, zasobnika i przejścia do Classic (kod jest; zostaje test) | P1 | S | — |
| ⬜ ❓ | B-01 | Wariant „slim”; CEF zostaje | P2 | M | DEC-3 |
| 🧪 | REL-17 | Wydanie 0.20.0-alpha.3 (jeden instalator, niepodpisany Prerelease); odbiór właściciela | P1 | — | Windows |
| ⬜ 👤 | REL-02 | Podpis kodu (certyfikat) | P1 | — | — |

Wydanie `0.20.0-alpha.3`: [zasady i publikacja](release/RELEASE.md).

## Jak agent wybiera zadanie

1. Jeśli właściciel wskazał zadanie, rób to wskazane.
2. Inaczej: pierwszy wiersz ⬜ z bieżącej tabeli „Plan …” (dziś: audyt jakości QP, potem resztówki „Planu UI 2026-12” po A+), którego zależności są ✅/🧪 i którego kolumna
   „Gdzie” pasuje do twojej maszyny (Linux → tylko logika i Python; Windows → wszystko).
3. Gdy plan jest zrobiony: „Pozostałe otwarte” bez 👤 i ❓.
4. Karta w [`BACKLOG.md`](BACKLOG.md) (szukaj `### <ID>`) to definicja ukończenia. Rozmiar `L` dziel na
   podzadania (`A-01a`, `A-01b`) i rób po kolei.
5. Po zakończeniu w tym samym PR: `⬜` → `✅` (lub `🧪`, jeśli zostaje test właściciela) z linkiem do PR
   i wpis w `STATUS.md` → „Dziennik zmian”.
6. Nowy błąd: nowa karta w `BACKLOG.md` (kolejne wolne ID w obszarze) i wiersz w tabeli „Plan”.
   Nie naprawiaj go w niezwiązanym PR.

Legenda: ⬜ do zrobienia · ✅ zrobione · 🧪 zrobione, czeka na test właściciela · 🔧 kod w PR, nieskompilowany ·
👤 tylko właściciel · ❓ czeka na decyzję (`DEC-*` w `BACKLOG.md`) · Rozmiar: S / M / L.
