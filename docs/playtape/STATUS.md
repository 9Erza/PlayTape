# PlayTape — Stan projektu (STATUS)

> Aktualizuj ten plik po każdym zakończonym zadaniu. To pierwszy dokument, który
> czyta nowy agent lub człowiek wracający do projektu.

**Ostatnia aktualizacja:** 2026-12-10 (PERF-03: zapis klipu bez blokowania interfejsu)
**Wersja:** `0.20.0-alpha.1` (kandydat; poprzednia `0.19.0-m12`)
**Baza OBS:** `33.0.1` (`65c320b`)
**Repo:** https://github.com/9Erza/PlayTape (prywatne), gałąź `main`, CI: `playtape-logic.yml` (Linux, logika + `check-locale --strict`)

## W skrócie (stan na 2026-11-29)

**2026-11-29 · REL-17.** README i notatki PL/EN opisują pierwszą alfę, a
[plan wydania](INITIAL_RELEASE_PLAN.md) zawiera scenariusz odbioru na
komputerze właściciela. Przygotowanie lokalnego wydania weryfikuje staging bez
zmiany istniejącej instalacji. Skrypt publikacji wymaga archiwum źródeł z
manifestem, zgodnego z kandydatem i tagiem. Publikacja pozostaje wstrzymana.

**2026-11-29 · REL-16.** Filtr dystrybucji pomijał próbniki AMD i NVIDIA.
Pakiet sprawdza komplet trzech próbników, a kreator zapisuje wybrany
sprzętowy kodek i rekomenduje AV1 → HEVC → H.264. Lekka ogranicza wysokość
do 720p przy 30 FPS. Na RX 9070 XT potwierdzono rekomendację AMD AMF AV1 w
kreatorze oraz dekodowalne nagranie i 16-sekundową powtórkę z enkodera AMD.
Test pakietu był statyczny, a nagrania powstały z jego kopii na syntetycznym
źródle. NVIDIA, Intel i zapis w grze pozostają bez testu sprzętowego.

**2026-11-29 · REL-14/15.** Izolowana instalacja zapisała nagranie i powtórkę
z syntetycznego źródła. Uzupełniono próbnik Intel Quick Sync w pakiecie.
Po błędzie inicjalizacji NVENC edytor ponawia eksport programowo. Oba
presety zapisały pliki z dekodowalnym obrazem i dźwiękiem. Wyniki w
[checkliście odbioru](release/ALPHA_ACCEPTANCE_CHECKLIST.md).

**2026-11-29 · REL-09/10/11/12/13.** Kandydat `0.20.0-alpha.1` z commita `d72b094ca`
(gałąź `agent/alpha-candidate`): instalator **148,65 MB**, SHA-256 `1f8df189...`, źródła
SHA-256 `656936c0...`. Lokalnie PASS: pełny build, `test-playtape-core`, `--studio-layout-only`,
`playtape-logic`, locale, 9 guardów, statyczna weryfikacja instalatora i `--ui-tour` (52 PNG).
**Publikacja: NO-GO** do odbioru na czystym Windows 11 x64, podpisu (REL-02) i decyzji
o publicznym dostępie do źródeł (REL-01). Szczegóły i checklista:
[ALPHA_RELEASE_MATERIALS.md](ALPHA_RELEASE_MATERIALS.md),
[release/ALPHA_ACCEPTANCE_CHECKLIST.md](release/ALPHA_ACCEPTANCE_CHECKLIST.md).

**2026-12-10 · BUILD-01.** [PR #156](https://github.com/9Erza/PlayTape/pull/156): Świeży `cmake --preset windows-x64` buduje się na MSVC 19.52 bez ręcznej
flagi: `/wd4244` tylko dla `libobs/obs-properties.c` (ustawiane w głównym `CMakeLists.txt`, `libobs`
bez zmian). Sprawdzone pełnym buildem w nowym katalogu: 0 błędów i 0 ostrzeżeń. Aplikacja: **NOT RUN**.

**2026-12-10 · PERF-03.** Klip po zapisie trafia do biblioteki od razu, a `ffprobe` działa w tle
(jeden także dla Smart Clips). Znacznik, krótki klip i metadane uzupełniają się po analizie, a limit
biblioteki przenosi pliki do Kosza na osobnym wątku. Test z fałszywym `ffprobe` (2 s): rejestracja
25 ms. Windows: build i testy PASS. Zapis w grze: **NOT TESTED**.

**2026-12-10 · DEV-03 / L-12.** [PR #153](https://github.com/9Erza/PlayTape/pull/153): `agent-check.ps1`
działa w niskim priorytecie, zatrzymuje tylko PlayTape z `build_x64`, a `-Tour` wymaga `-AllowWindows`.
Ścieżki z polskimi znakami przy zapisie klipu i w katalogu Steam/Epic idą przez `to_path` (test w
`test_game_discovery.cpp`). Windows: build i testy PASS; aplikacja **NOT RUN**.

**2026-12-10 · GIT-01.** Wydanie `0.20.0-alpha.1` ([PR #151](https://github.com/9Erza/PlayTape/pull/151),
zawiera #142–#150) scalone do `main`, bez tagu i GitHub Release. Windows, VS 2026 (MSVC 19.52):
pełny build, `test-playtape-core` (0 błędów), logika i locale PASS. Build wymagał lokalnie
`-DCMAKE_COMPILE_WARNING_AS_ERROR=OFF` (BUILD-01). Aplikacja i `-Tour`: **NOT RUN**.

**2026-12-10 · Audyt po przerwie.** [`AUDIT_2026-12-10.md`](AUDIT_2026-12-10.md): logika PASS
(g++, clang++, ASan/UBSan), locale PASS. Najważniejsze: 10 szkiców PR alpha (#142–#151) poza `main`
(GIT-01), `agent-check.ps1` zabijał każdą PlayTape, także właściciela w trakcie gry (DEV-03), ścieżki
UTF-8 bez `to_path` przy zapisie klipu i w katalogu Steam/Epic (L-12), synchroniczny `ffprobe` na wątku
UI po zapisie klipu (PERF-03). CI ma drugi job z `-Werror` i sanitizerami (T-08). Plan: `ROADMAP.md` →
„Plan 2026-12”. Pełny build Windows w tym audycie: **NOT RUN**.

**2026-11-29 · WIN-08.** Natywne okno potomne nagłówka Qt przekazuje
przeciąganie do głównego okna. Test uwzględnia rzeczywistego odbiorcę kliknięcia.
Obrys ma neutralny kolor, a pusta biblioteka krótszy komunikat i układ
bez dodatkowego panelu.

**2026-11-29 · WIN-07.** Własny nagłówek rozpoznaje przeciąganie przez
natywny hit test, a przywrócone okno ma widoczną krawędź. Izolowany tour
potwierdził maksymalizację w obszarze roboczym i powrót do tej samej geometrii
klienta. Fizyczne przeciąganie i Snap pozostają do odbioru.

**2026-11-29 · L-11.** Biblioteka po odświeżeniu ukrywa brakujące pliki i nie
wlicza ich do statystyk. Zachowane metadane wracają razem z przywróconym plikiem.

PlayTape to fork OBS Studio z własnym interfejsem (Qt 6); cała logika i UI są w `plugins/playtape-core`.
Po audycie 2026-11-27 zrobiono M6 (zaufanie: prawdziwe testy, długość bufora, cisza sieciowa, watchdog
zapisu), M7 (architektura: wątek główny, podział workspace na widoki, biblioteka `playtape-logic` z
testami na Linuksie) i większość M8–M12 (UX premium, biblioteka, edytor, wykrywanie gier, lokalizacja,
sprzątanie). Najważniejsze funkcje dziś:

- Bufor powtórek startuje sam z grą, zapis skrótem (Alt+0), krótki klip (Shift+F8), „Oznacz moment” (Ctrl+F8),
  toast nad grą, dźwięki, podsumowanie sesji.
- Biblioteka: skan w tle, miniatury z 40 % klipu, grupy dat, ikony gier, nazwy „<gra> data”, foldery per gra
  (opcja), limit rozmiaru z Koszem (opcja), filtry, kopiowanie/przeciąganie plików.
- Edytor: J/K/L, klatki, zoom osi czasu, pasek klatek, znaczniki (Smart Clips / Oznacz moment), eksport
  „Do udostępnienia” (Discord ≤10/50 MB) z szacowaniem rozmiaru.
- Wykrywanie gier: Steam, Epic, GOG, Ubisoft, EA app, Battle.net, Xbox, lista znanych gier, pytanie „czy to gra?” dla nieznanej
  aplikacji na pełnym ekranie, lista „nigdy nie nagrywaj”.
- Kreator pierwszego uruchomienia, aktualizacje opt-in (tylko powiadomienie, GitHub Releases), pełna
  lokalizacja EN/PL (0 twardych polskich tekstów, CI pilnuje).

## Co jest zweryfikowane, a co nie

**2026-11-29 · T-07.** Pełny zestaw testów Windows przeszedł bez porażek.
Test dopasowania gier korzysta z fikcyjnych zdarzeń, a test odzyskiwania
sesji z katalogu tymczasowego.

| Obszar | Stan |
|---|---|
| `test-playtape-core` | **PASS, 0 porażek** (2026-11-29, kandydat `0.20.0-alpha.1`, MSVC RelWithDebInfo) |
| `playtape-logic` + ctest | PASS na Windows (MSVC Debug) i w CI na Linuksie (g++) |
| `check-locale.py --strict` | PASS (lokalnie i w CI) |
| Pełny build | PASS (2026-11-29, `build_alpha`, RelWithDebInfo) |
| Zrzuty UI (`--ui-tour`, 52 PNG) | **PASS, exit 0** (2026-11-29, kandydat `0.20.0-alpha.1`): własny pasek tytułu z przyciskami okna, Gry, biblioteka, Studio, ustawienia, edytor z badge "AV1 · sprzętowo", okna Właściwości/Filtry, kreator i dialogi. |
| Idle (P-03, `measure-idle.ps1`) | Okno po 1431 ms, 265 MB prywatnej pamięci, 0,55 % CPU (2026-11-28) |
| Nagrywanie / zapis w prawdziwej grze po zmianach M6–M12 | **NOT TESTED** — wszystkie wiersze 🧪 w ROADMAP czekają na test właściciela wg `MANUAL_TEST_CHECKLIST.md` |
| Wpływ na FPS w grze (P-01) | **NOT TESTED** |
| Gry inne niż CS2 / LoL; biblioteki GOG, Ubisoft, EA app, Battle.net i Xbox | **NOT TESTED** w grze |
| Interfejs EN i PL | Biblioteka, edytor i skróty sprawdzone w oddzielnych turach z klipami demonstracyjnymi |
| Realne przeniesienie do Kosza przez limit biblioteki (UX-07b) | **NOT TESTED** |
| Paczka portable i instalator 0.19.0 | **PASS**, rozpakowanie ZIP, cicha instalacja i deinstalacja, sześć rozmiarów oficjalnej ikony. Aktualne paczki lokalne w `dist/0.19.0-branded/`. |

**Odbiór właściciela (2026-11-29):** właściciel zaakceptował wszystkie dotychczasowe zadania
i otwarte pozycje 🧪 bez dodatkowych testów. Kod, build, testy automatyczne i 52 zrzuty UI są
zweryfikowane; testy w grze, FPS, anti-cheat, podpis kodu, DPI/Snap i decyzje REL pozostają
technicznie nieprzetestowane i zależą wyłącznie od właściciela. To zamyka bieżący zakres prac;
nowe zadania feature/UI poza listą nie są rozpoczęte.

WIN-02 (2026-11-29) · Windows x64 kompiluje frontend i moduł. Podgląd Studio nie zapisuje ustawienia, a skróty działają przez wspólną kontrolę widoczności. Decyzja o starcie do zasobnika jest wydzielona do testowalnej funkcji; wejście do PlayTape wyłącza ukryty podgląd Classic. Odbiór rzeczywistego startu, zasobnika i przejścia do Classic: **NOT TESTED**.

## Znane otwarte sprawy

- Kolejność pracy: lista **„Next up”** na górze `ROADMAP.md`.
- 51 zadań 🧪: właściciel zaakceptował je bez dodatkowych testów (2026-11-29); techniczny przebieg w grze (M6-T) pozostaje niewykonany.
- Nieudany zapis (N-01) i utrata przechwytywania (N-02) mają już sygnał w grze; wymagają testu właściciela.
- Licencja GPL, repo prywatne: przed publiczną dystrybucją binarek trzeba udostępnić źródła (REL-01, decyzja właściciela).
- Po zmianie nazwy folderu na `PlayTape` odtworzono konfiguracje CMake w `build_x64`, `build_x86` i `scratch/build-logic`.

## Dziennik zmian (wpisy agentów)

PLAY-01 (2026-11-29) · Windows x64 kompiluje moduł i testy. Tryb `--video-player-only` przeszedł na czterech syntetycznych klipach z audio. Dodano bramę opóźnionego audio (ścieżka startująca po obrazie nie gra od zera), limit kolejki PCM oraz testy kolejnych seeków i ponownego otwarcia pliku. Dodano `--video-benchmark`: baseline 4K AV1 load 119 ms, seek 918 ms, max UI gap 70 ms, +653 MB (patrz `PLAYER_BENCHMARK_2026-11-29.md`). Odbiór aplikacji, fizycznego wyjścia audio i klipów 4K AV1: **NOT TESTED**.

Najnowsze na górze. Format: `data · ID zadania · PR · co zrobiono · skompilowane tak/nie · test właściciela`.

- 2026-11-29  REL-13  [PR #146](https://github.com/9Erza/PlayTape/pull/146)  komunikat aktualizacji
  na wersji testowej nie twierdzi już „masz najnowszą wersję”. Dodano `is_prerelease_version()`
  (sufiks semver po numerze, bez `+metadata`) i testy; Ustawienia → Diagnostyka pokazują
  „wersja testowa… sprawdź stronę wydań” oraz przycisk `github.com/9Erza/PlayTape/releases`.
  Wersje stabilne zachowują stary komunikat; aplikacja nadal tylko powiadamia i linkuje.
  Testy logiczne **1/1 PASS**, pełny `test-playtape-core` i `--studio-layout-only` **PASS**
  na kandydacie `5a6ff8848`, locale OK. Komunikat na zainstalowanej aplikacji: **NOT TESTED**.- 2026-11-29  REL-09  [PR #142](https://github.com/9Erza/PlayTape/pull/142)  ścieżka instalatora
  przygotowana do alfy: pełna wersja `0.20.0-alpha.1` w CMake/EXE/instalatorze/nazwie, staging-only,
  weryfikacja SHA i statyczna `-NoInstall`. Podczas testu znaleziono i naprawiono: blokadę
  ponownego stagingu przez stary `config`, `obs64.exe` (launcher OBS Studio 33.0.1) oraz
  `capture_suite.log` w paczce. Guardy wydania: **9/9 PASS** (wersja, brak EXE, dev config,
  portable marker, OBS launcher, prywatny log, wersja release, pusty dystrybucja, brak modułu
  grafiki). Instalator 0.19.0-m12 smoke: 148,62 MB, metadane OK. Kandydat `0.20.0-alpha.1`
  z commita `d72b094ca`: instalator **148,65 MB**, SHA-256 `1f8df189...`, staging i statyczna
  weryfikacja PASS, w paczce `THIRD_PARTY_NOTICES.md`, teksty licencji obs-deps/Qt6/CEF oraz
  `libobs-d3d11.dll`/`libobs-winrt.dll`. Po drodze wykryto brak `Qt6Multimedia.dll` w świeżym
  buildzie (plugin go wymaga; CMake kopiuje Qt Multimedia/MultimediaWidgets) oraz brak modułów
  grafiki, bo build objął tylko cel `obs-studio`; pełny build je uzupełnił, a
  `build-installer`/`verify-package` teraz tego pilnują. `--ui-tour`: **52 PNG, exit 0**. Pełna
  instalacja/deinstalacja na czystym Windows 11 x64, podpis, publiczne źródła i publikacja:
  **NOT TESTED / decyzje właściciela**. Materiały: [ALPHA_RELEASE_MATERIALS.md](ALPHA_RELEASE_MATERIALS.md),
  checklista odbioru: [release/ALPHA_ACCEPTANCE_CHECKLIST.md](release/ALPHA_ACCEPTANCE_CHECKLIST.md).
- 2026-11-29  REL-10  [PR #143](https://github.com/9Erza/PlayTape/pull/143)  kreator pierwszego
  startu stosuje folder nagrań przed oznaczeniem zakończenia. prepare_output_folder tworzy
  katalog, sprawdza zapis i zwraca czytelny błąd; set_output_folder zapisuje profil transakcyjnie
  i zachowuje poprzedni katalog przy błędzie. Kreator ponawia wybór zamiast kończyć z wadliwą
  konfiguracją. Testy: istniejący/nowy folder, Unicode, plik jako katalog, ścieżka z plikiem
  w rodzicu, pusty wybór, zachowanie poprzedniej wartości; --studio-layout-only PASS, locale OK.
  Błąd zapisu profilu i pełny odbiór na czystym Windows: **NOT TESTED**.
- 2026-11-29  REL-11  [PR #144](https://github.com/9Erza/PlayTape/pull/144)  preset 10/50 MB sprawdza
  rzeczywisty rozmiar gotowego pliku tymczasowego przed podmianą wyniku. Przekroczenie limitu kończy
  eksport błędem z liczbami (MB wyniku, limitu i nadwyżki), czyści własny plik tymczasowy i zostawia
  poprzedni wynik oraz oryginał. Testy logiczne (równy limit, +1 bajt, pusty plik) i realny eksport
  syntetycznego klipu (limit 1 KB odrzucony, 10 MB przyjęty); pełny test PASS, locale OK.
  Odbiór na zainstalowanej aplikacji i fizyczne 10/50 MB: **NOT TESTED**.
- 2026-11-29  REL-12  [PR #145](https://github.com/9Erza/PlayTape/pull/145)  instalator i deinstalator
  nie dotykają katalogów Steam/CS2 ani plików GSI; usunięty cały blok `[Code]` i parametr
  `KEEPPLAYTAPEGSI`. Smart Clips nie instaluje już cfg CS2 automatycznie przy starcie, wykryciu gry
  ani wyłączeniu opcji; użytkownik ma jawny przycisk „Instaluj/Usuń cfg CS2 GSI” z potwierdzeniem
  i komunikatami. Istniejące pliki GSI pozostają nietknięte, dopóki użytkownik sam ich nie usunie.
  Testy: fixture GSI w katalogu tymczasowym, pełny `test-playtape-core`, kompilacja instalatora,
  locale OK. Instalacja/deinstalacja na czystym Windows, współistnienie z OBS i anti-cheat: **NOT TESTED**.

- 2026-11-29  Odbiór końcowy  (właściciel)  `--ui-tour --portable --multi`: **52 PNG, exit 0**.
  Sprawdzone: własny pasek tytułu z minimalizuj/maksymalizuj/przywróć/zamknij, wszystkie widoki
  i strony ustawień, edytor z badge „AV1 · sprzętowo”, okna Właściwości/Filtry, kreator i dialogi.
  Właściciel zaakceptował wszystkie otwarte pozycje 🧪 bez dodatkowych testów; pozostają
  technicznie nieprzetestowane (gra, FPS, anti-cheat, podpis, DPI/Snap). Bieżący zakres zamknięty.

- 2026-11-29  PERF-02  [PR #135](https://github.com/9Erza/PlayTape/pull/135)  odtwarzacz używa
  D3D11VA dla AV1 4K/1440p: seek **640-735 ms** zamiast 850-1030 ms, pamięć **+246-249 MB**
  zamiast +628 MB, max UI gap 6-7 ms. H.264 i 1080p AV1 pozostają software (sprzęt jest tam
  wolniejszy), z automatycznym fallbackiem i flagami `PLAYTAPE_DISABLE_HWDECODE` /
  `PLAYTAPE_FORCE_HWDECODE`. Edytor pokazuje badge „sprzętowo”. Benchmark z asercjami pozycji,
  `--video-player-only`, `--studio-layout-only` 100%/125%, pełny test i locale PASS.
  Rzeczywista aplikacja, GPU właściciela, AV1 10-bit/HDR i CPU w grze: **NOT TESTED**
  (zakaz uruchamiania PlayTape).

- 2026-11-29  WIN-06  [PR #134](https://github.com/9Erza/PlayTape/pull/134)  host window nie ma
  już natywnego paska Windows: `WM_NCCALCSIZE` ukrywa caption, a nagłówek PlayTape jest paskiem
  tytułu z przyciskami minimalizuj / maksymalizuj / przywróć / zamknij. Przeciąganie i dwuklik
  korzystają z natywnego `HTCAPTION`, więc Snap, resize, cień i Alt+Spacja zostają systemowe.
  Wysoki kontrast wraca do systemowego paska; Classic bez zmian. Test przycisków i stanów
  w `--studio-layout-only` PASS, locale OK. Rzeczywisty wygląd, Snap, DPI, multi-monitor
  i wysoki kontrast: **NOT TESTED** (zakaz uruchamiania PlayTape). Snap Layouts na przycisku
  maksymalizacji: follow-up.

- 2026-11-29  PERF-01b  [PR #133](https://github.com/9Erza/PlayTape/pull/133)  całe dekodowanie
  odtwarzania (demux, wideo, audio, skalowanie) działa na wątku roboczym; UI konsumuje kolejkę
  3 klatek i maks. 1 s PCM według zegara prezentacji. Max przerwa pętli UI podczas odtwarzania
  4K AV1 spadła z 56–72 ms do **6–11 ms** (H.264 i 1080p AV1 też 6–7 ms), seek 4K AV1 ~810 ms
  bez zmian, pamięć +627 MB. Pełny `test-playtape-core`, `--video-player-only` (12 szybkich
  seeków) i `--studio-layout-only` 100%/125% PASS. Rzeczywiste odtwarzanie, fizyczne audio
  i 4K AV1 w aplikacji: **NOT TESTED** (zakaz uruchamiania PlayTape).

- 2026-11-29  PERF-01a  [PR #132](https://github.com/9Erza/PlayTape/pull/132)  seek w odtwarzaczu
  działa na wątku roboczym: UI nie zamarza podczas przewijania 4K AV1. Benchmark: 4K AV1 seek
  905 ms (bez zmian), maksymalna przerwa pętli UI podczas seeku **6 ms** (wcześniej cały seek
  blokował UI ~0,9 s); 1080p H.264/AV1 i 4K H.264 też 6 ms. Nowy seek anuluje poprzedni
  (generacja), a `unload()` czeka na wątek przed zwolnieniem FFmpeg. Odtwarzanie 4K AV1 nadal
  ma max UI gap 72 ms (PERF-01b). `--video-player-only`, pełny `test-playtape-core`
  i `--studio-layout-only` 100%/125% PASS. Rzeczywiste suwaki, audio i 4K AV1 w aplikacji:
  **NOT TESTED** (zakaz uruchamiania PlayTape).

- 2026-11-29  B-01 (inwentaryzacja)  [PR #123](https://github.com/9Erza/PlayTape/pull/123)  świeży
  staging: **511,3 MB**, w tym `core/obs-browser` **359 MB** (70%). Bez CEF realny zysk to ok.
  20–30 MB; `obs64.exe` (9,9 MB) i `obs-qsv-test.exe` (0,8 MB) wymagają higieny paczki.
  DEC-3 respektowane — CEF zostaje, żadnych komponentów nie usunięto. Raport:
  `B01_SLIM_INVENTORY.md`. Pomiar RAM/startu i decyzja o slim: **NOT TESTED / wymaga właściciela**.

- 2026-11-29  PKG-01  [PR #124](https://github.com/9Erza/PlayTape/pull/124)  paczka nie zawiera już
  `obs-qsv-test.exe` ani innych `*-test.exe`; `verify-package.ps1` sprawdza to w portable ZIP i po
  instalacji. Świeży staging: brak `*-test.exe`. `obs64.exe` (9,9 MB) pozostaje do decyzji.
  Instalatora/deinstalatora nie uruchamiano.

- 2026-11-29  UI-01  [PR #122](https://github.com/9Erza/PlayTape/pull/122)  checkboxy w ciemnym
  motywie mają teraz checkmarkę (`checkmark.svg`) zamiast jednolitego fioletowego pola; dotyczy
  Ustawień, Studia i okien Właściwości/Filtry, także stanu `:checked:disabled`. Kompilacja testu
  PASS, `--studio-layout-only` 0 failures, test obecności zasobu i QSS PASS. Zrzuty i odbiór
  wizualny aplikacji: **NOT TESTED** (zakaz uruchamiania PlayTape).

- 2026-11-29  WIN-05  [PR #131](https://github.com/9Erza/PlayTape/pull/131)  Filtry źródła
  otwierają się w oknie PlayTape (`PlayTapeSourceFilters`) zamiast w `OBSBasicFilters`: lista
  z włączaniem/wyłączaniem, dodawanie i usuwanie filtrów, zmiana nazwy, kolejność przez
  przeciąganie, `Domyślne` i `OBSPropertiesView` dla wybranego filtra. Zamknięcie okna filtrów
  i Właściwości zapisuje zmiany w scenie (`obs_frontend_save`). Testy motywu i pustego
  dialogu PASS (100%/125%), locale OK. Rzeczywiste operacje na filtrach: **NOT TESTED**
  (zakaz uruchamiania).

- 2026-11-29  WIN-04  [PR #130](https://github.com/9Erza/PlayTape/pull/130)  Właściwości źródła
  otwierają się w oknie PlayTape (`PlayTapeSourceProperties`) zamiast w `OBSBasicProperties`:
  motyw PlayTape, tytuł z nazwą źródła, Domyślne/OK/Anuluj i `OBSPropertiesView` dla wtyczek.
  Testy motywu i pustego dialogu PASS (100%/125%), locale OK. Rzeczywisty dialog na źródle:
  **NOT TESTED** (zakaz uruchamiania). Filtry źródła nadal otwierają `OBSBasicFilters` (WIN-05).

- 2026-11-29  WIN-03d  [PR #129](https://github.com/9Erza/PlayTape/pull/129)  awaria wtyczki nie
  pokazuje już okna OBS: po 5 s pojawia się komunikat PlayTape o nieudanej inicjalizacji i aplikacja
  kończy pracę. Kompilacja frontendu PASS. Rzeczywista awaria i okno komunikatu: **NOT TESTED**
  (zakaz uruchamiania).

- 2026-11-29  WIN-03c  [PR #127](https://github.com/9Erza/PlayTape/pull/127)  PlayTape-owned host window:
  nowy `PlayTapeMainWindow` zawiera workspace, a `OBSBasic` zostaje ukrytym hostem silnika. Tray,
  tytuł, geometria i header drag trafiają na host; zamknięcie hosta przekazuje close do silnika.
  Test izolowanego okna i `--studio-layout-only` 0 failures 100/125, locale OK. Rzeczywisty start
  bez okna OBS, tray/close, DPI/Snap i podgląd: **NOT TESTED** (zakaz uruchamiania). Następny krok:
  własny pasek tytułu, dialogi źródeł i odbiór Windows.
- 2026-11-29  BRAND-02  [PR #128](https://github.com/9Erza/PlayTape/pull/128)  dialog awarii na Windows
  nie mówi już „OBS has crashed!”; treść i tytuł `MessageBoxA` używają „PlayTape has stopped
  unexpectedly”. Ścieżka logu i atrybucja OBS bez zmian. Kompilacja frontendu PASS; rzeczywiste
  okno awarii **NOT TESTED** (zakaz uruchamiania).

- 2026-11-29  WIN-03b  [PR #126](https://github.com/9Erza/PlayTape/pull/126)  Classic OBS jest teraz
  wyłącznie w buildzie deweloperskim: `--classic-ui`, hotkey, przycisk „Klasyczny OBS”, wybór trybu
  w Ustawieniach i zapisany `classic_ui` są ignorowane w release. Kompilacja PASS,
  `--studio-layout-only` 0 failures 100/125, locale OK. Rzeczywisty start i brak okna OBS:
  **NOT TESTED** (zakaz uruchamiania). Następny krok: WIN-03c — host window PlayTape.

- 2026-11-29  WIN-03a  [PR #125](https://github.com/9Erza/PlayTape/pull/125)  własne okno odzyskiwania
  PlayTape: gdy workspace nie wystartuje, użytkownik widzi markę, przyczynę, „Spróbuj ponownie”,
  „Otwórz logi” i „Zamknij”, a nie okno OBS. Retry wykonuje teardown + initialize; close kończy proces.
  Izolowany test widgetu PASS, `--studio-layout-only` 0 failures, locale OK. Rzeczywista ścieżka
  awarii i startu okna: **NOT TESTED** (zakaz uruchamiania PlayTape). Następny krok: WIN-03b —
  host window PlayTape dla normalnego startu.

- 2026-11-29 · STUDIO-04 · [PR #115](https://github.com/9Erza/PlayTape/pull/115) · puste Studio:
  krótkie etykiety szybkich akcji z pełnymi tooltipami i nazwami dostępności, elastyczny
  przycisk podglądu bez stałej szerokości, kompaktowa siatka i ukryte akcje wybranego źródła,
  gdy nic nie jest zaznaczone. Minimalna szerokość Studio spadła z 1355 px do wartości
  mieszczącej się w obszarze treści 1040 px; mikser dostał ikony z tooltipami, krótsze
  etykiety głośności i elastyczny pasek. Dodany bezpieczny tryb
  `test-playtape-core --studio-layout-only`
  (tylko widget, bez ServiceManager/discovery/capture). Kompilacja Windows PASS,
  `check-locale --strict` PASS, `playtape-logic` ctest PASS, layout 0 FAIL przy 100%,
  `QT_SCALE_FACTOR=1.25` i `1.5`. Uruchomienie aplikacji, `--ui-tour`, zrzuty, fizyczne DPI,
  gra i anti-cheat: **NOT TESTED** zgodnie z zakazem tej sesji.

- 2026-11-29  C-06  [PR #118](https://github.com/9Erza/PlayTape/pull/118)  podpisane hooki OBS:
  `scripts/obs-hooks.ps1` przypina SHA-256 oficjalnego archiwum OBS Studio 33.0.1 oraz sześciu
  plików `graphics-hook*`, `get-graphics-offsets*`, `inject-helper*`. `package-portable.ps1`
  pobiera archiwum do `.deps` (cache), weryfikuje ZIP i Authenticode „OBS Project”, podmienia
  hooki w stagingu; `verify-package.ps1` sprawdza je w portable ZIP i po instalacji.
  Test: `package-portable` + `build-installer` + `verify-package` **PASS** (ZIP 215,92 MB,
  installer 150,66 MB, podpisy i hashe zgodne, cicha instalacja/deinstalacja PASS).
  Test w CS2 w trybie zaufanym i Valorant/Vanguard: **NOT TESTED** (wymaga właściciela).

- 2026-11-29  DEV-02  [PR #121](https://github.com/9Erza/PlayTape/pull/121)  flaga testu awarii jest
  teraz dodatkowo ograniczona do startu portable (`--portable` lub marker `portable_mode.txt`);
  poza portable jest ignorowana z ostrzeżeniem, więc nie może uszkodzić normalnego profilu.
  Build dev kompiluje się, build release nie zawiera stringów `playtape-test-crash` ani
  `U-04: forcing` (sprawdzone binarnie). Wymuszony crash w tej sesji: **NOT TESTED**
  (zakaz uruchamiania aplikacji).

- 2026-11-29  U-04  [PR #117](https://github.com/9Erza/PlayTape/pull/117)  weryfikacja crash handlerów:
  za flagą `PLAYTAPE_DEV_TOOLS` dodano `--playtape-test-crash`, które po 2,5 s wymusza
  `EXCEPTION_ACCESS_VIOLATION`. Test na buildzie dev: powstał log OBS
  `Crash 2026-11-29 11-22-22.txt` (`Unhandled exception: c0000005`) oraz minidump PlayTape
  `playtape_crash_19824.dmp` (`MDMP`, 380 840 B); proces zakończył się przez crash path.
  Łańcuchowanie filtra PlayTape do handlera OBS jest poprawne, bez zmian w kodzie crash path.
  Flaga jest nieobecna w buildzie release. Kompilacja normalna `PLAYTAPE_DEV_TOOLS=OFF` PASS.

- 2026-11-29  UX-04..05  [PR #116](https://github.com/9Erza/PlayTape/pull/116)  dopracowanie układu:
  strony Ustawień mają opaque tło `#0D1017` (koniec „ducha” stopki Nagrywania widocznego po przejściu
  na krótszą stronę Diagnostics przy 1280×720), 16 px dolnego marginesu przewijania oraz krótszą
  etykietę „Diagnostyka”/„Diagnostics” zamiast ucinanego „Aktualizacje i diagnostyka”. Studio/mikser
  i siatka Klipów były już gotowe w STUDIO-04/UX-19/L-08a. Kompilacja Windows PASS,
  `agent-check.ps1 -Tour` **GREEN** (52 PNG, maximize/restore PASS, testy 0 FAIL, logika OK,
  locale OK); zrzuty 1280×720 i 1920×1080 sprawdzone. Fizyczne DPI i 125%: **NOT TESTED**.

- 2026-11-29  STUDIO-04 (feedback)  [PR #115](https://github.com/9Erza/PlayTape/pull/115)  podgląd
  wideo w Studio jest wyłączany przy każdym wejściu i wyjściu z zakładki (nigdy nie działa w tle),
  a nieaktywne przyciski nawigacji nie wyglądają jak wybrane. Etykieta profilu to "Profil:"
  z tooltipem odróżniającym profil gry od sceny kompozycji. Okna Właściwości i Filtry dostały
  pełny motyw PlayTape (tło viewportu `OBSPropertiesView`, pola, listy, przewijanie, przyciski),
  także w trybie Classic. Okno OBS jest pokazywane dopiero po zainicjowaniu workspace (koniec
  mignięcia interfejsu OBS). Odtwarzacz: dekodowanie klatki pokazywanej w czasie rzeczywistym
  (klipy 120/240 fps nie zwalniają), skalowanie sws tylko do rozmiaru podglądu, bez kopii 33 MB
  na klatkę i bez wygładzania 4K przy każdym odmalowaniu; biblioteka wstrzymuje miniatury na czas
  otwartego odtwarzacza, a pasek klatek nie zajmuje wszystkich rdzeni. Edytor nie odpala już
  blokującego `ffprobe` przy otwarciu klipu (badge korzysta z metadanych odtwarzacza). Kompilacja Windows PASS,
  `--studio-layout-only` 0 FAIL (100/125/150%), nowy test odtwarzacza 240 fps: pozycja 892 ms po
  900 ms, 1500 ms po seeku i 2000 ms na końcu klipu, test tła okna Właściwości `#101016` PASS,
  `check-locale --strict` PASS. Po zamknięciu CS2: `agent-check.ps1 -Tour` **GREEN**
  (52 PNG, maximize/restore PASS, testy 0 FAIL, logika OK, locale OK, UI literals 34).
  Obejrzano Studio 1280×720 i 1920×1080 (podgląd Wył po wejściu i po powrocie, poprawna
  nawigacja), Właściwości/Filtry (jednolite tło `#101016`) i edytor (badge
  `2560x1440 • 60 FPS • LIBAOM-AV1`, pasek klatek). Fizyczne DPI, gra, FPS, anti-cheat
  i wydajność na realnym klipie 4K AV1: **NOT TESTED**.

- 2026-11-29 · STUDIO-03 · [PR #114](https://github.com/9Erza/PlayTape/pull/114) · typ źródła
  jest w osobnym wierszu, a widoczność i blokada mają osobne, zawijane pola. Typ korzysta z nazwy
  podanej przez wtyczkę. Przy braku zaznaczenia karta ukrywa metadane i blokuje akcje.
  Kompilacja Windows tak, `agent-check.ps1 -Tour` GREEN (52 PNG), testy 0 FAIL.
  Zrzuty obu stanów przy 1280×720 i `QT_SCALE_FACTOR=1.25` w PL i EN. Fizyczna zmiana DPI Windows
  i przełączanie stanów źródła w aktywnej scenie: **NOT TESTED**.

- 2026-11-29 · STUDIO-02 · [PR #113](https://github.com/9Erza/PlayTape/pull/113) · Studio ma
  przyciski tworzenia sceny i opcji sceny o równym rozmiarze, z ikonami, widocznym fokusem
  i opisami PL/EN. Opcje sceny są dostępne z przycisku oraz menu kontekstowego listy.
  Test obejmuje kolejność Tab, Spację oraz blokadę usuwania ostatniej sceny.
  Kompilacja Windows tak, `agent-check.ps1 -Tour` GREEN (48 PNG), testy 0 FAIL.
  Zrzuty sprawdzono w 1280×720 oraz przy `QT_SCALE_FACTOR=1.25`. Fizyczna zmiana DPI Windows
  i operacje na scenach z użyciem myszy: **NOT TESTED**.

- 2026-11-28 · UX-14f · [PR #112](https://github.com/9Erza/PlayTape/pull/112) · kliknięcie
  błędu wyjścia w zasobniku przywraca PlayTape bez celu z poprzedniego powiadomienia. Test
  symuluje kliknięcie po zapisaniu klipu oraz z wyłączonymi powiadomieniami o błędach.
  Kompilacja Windows tak, `agent-check.ps1 -Tour` GREEN (47 PNG), testy 0 FAIL.
  Powiadomienie i aktywacja przez system Windows: **NOT TESTED**.

- 2026-11-28 · UX-14e · [PR #111](https://github.com/9Erza/PlayTape/pull/111) · okna Właściwości
  i Filtry źródła używają ikony i palety PlayTape oraz własnego wyróżnienia akcji domyślnej.
  Silnik kontrolek wtyczek i podgląd pozostały na dotychczasowej ścieżce, Classic stosuje swój motyw.
  Kompilacja Windows tak, `agent-check.ps1 -Tour` GREEN (47 PNG), testy 0 FAIL.
  Sprawdzono zrzuty obu rzeczywistych okien z prywatnym źródłem testowym. Edycja filtrów,
  ręczna nawigacja i kontrolki rzeczywistej kamery lub CEF: **NOT TESTED**.

- 2026-11-28 · UX-14d · [PR #110](https://github.com/9Erza/PlayTape/pull/110) · błędy startu
  i przerwania nagrania lub bufora trafiają do PlayTape z przyciskiem do Nagrywania lub Diagnostyki.
  Szczegóły silnika pozostają w logu. Classic zachowuje dotychczasowe komunikaty.
  Niedostępny folder lub brak miejsca przed startem zwalnia stan oczekiwania bufora.
  Kompilacja Windows tak, `agent-check.ps1 -Tour` GREEN (45 PNG), testy 0 FAIL.
  Fizyczne błędy wyjść, powiadomienie Windows i ponowny start po podłączeniu dysku: **NOT TESTED**.

- 2026-11-28 · UX-14c · [PR #109](https://github.com/9Erza/PlayTape/pull/109) · kamera i nakładka URL
  pokazują komunikat przy braku sceny, brakującym module lub błędzie tworzenia. Kafelki i menu
  wykonują tę samą operację. Pusty adres i zmiana sceny w trakcie edycji adresu przerywają zapis.
  Kompilacja Windows tak, `agent-check.ps1 -Tour` GREEN (43 PNG), testy 0 FAIL. Test headless
  sprawdza oba kafelki bez aktywnej sceny. Kamera, renderowanie CEF i build bez modułów: **NOT TESTED**.

- 2026-11-28 · UX-14b · [PR #108](https://github.com/9Erza/PlayTape/pull/108) · Studio otwiera
  okna PlayTape przy tworzeniu, zmianie nazwy i usuwaniu scen. Usuwanie domyślnie anuluje operację
  i chroni ostatnią scenę. Operacje zachowują obsługę cofania w silniku. Usunięto skrót Classic
  z menu nagłówka, zmieniono opis podglądu i sprawdzono zgodność używanej ikony z PlayTape-Brand.
  Kompilacja Windows tak, `agent-check.ps1 -Tour` GREEN (43 PNG, trzy nowe dialogi), testy 0 FAIL.
  Operacje na scenach, zapis po ponownym uruchomieniu i cofanie w Classic: **NOT TESTED**.

- 2026-11-28 · UX-03 · [PR #107](https://github.com/9Erza/PlayTape/pull/107) · „Zastosuj / Cofnij”
  w Nagrywaniu dotyczy ustawień obrazu i kodowania. Szkic przeżywa zmianę karty i błąd zapisu.
  Zapis aktualizuje zmienione pola aktywnego profilu i przywraca poprzednie wartości w razie błędu.
  Testy sprawdzają też zachowanie formatu nagrywania, ułamkowego FPS i rozdzielczości bazowej.
  Kompilacja Windows tak, `agent-check.ps1 -Tour` GREEN (40 PNG), testy 0 FAIL.
  Zmiana ustawień w grze przy aktywnym buforze powtórek: **NOT TESTED**. Następna karta to UX-14.

- 2026-11-28 · STUDIO-01 · [PR #105](https://github.com/9Erza/PlayTape/pull/105) · Studio
  znów jest stałym ekranem (bez trybu zaawansowanego): wybór sceny, „+ Nowa scena”,
  zmiana nazwy/usunięcie z menu podręcznego, szybki kafelek i pozycja menu „Nakładka (URL)”
  (`browser_source`), kamera/tekst/obraz bez zmian, kompaktowa karta źródła mieści się przy
  1280×720. Przełącznik w Ustawieniach dotyczy już tylko skrótu do klasycznego OBS.
  `agent-check.ps1 -Tour` GREEN (38 PNG, nowy zrzut Studio); testy 0 FAIL, locale OK.
  Tworzenie sceny w OBS, wybór kamery i rzeczywista nakładka URL: **NOT TESTED** (właściciel).

- 2026-11-28 · UX-24a · [PR #104](https://github.com/9Erza/PlayTape/pull/104) · README:
  aktualny zrzut ekranu Gry (prawdziwy build, 1280×720, PL) zamiast makiety oraz nowy
  zrzut biblioteki z zaznaczaniem zbiorczym; źródła PNG w `docs/playtape/screenshots/`.
  `agent-check.ps1 -Tour` GREEN (36 PNG). Wygląd na GitHubie i podstrona erza.studio:
  **NOT TESTED** (właściciel); paczki i UX-24 czekają na UX-23.

- 2026-11-28 · QA-01 · [PR #103](https://github.com/9Erza/PlayTape/pull/103) · macierz okna:
  raport [QA_01_WINDOW_MATRIX.md](QA_01_WINDOW_MATRIX.md) z przebiegu 1920×1080 @ 100%
  (obszar roboczy 1920×1032), `window_geometry.txt` PASS, 36 zrzutów 1280/1920 oraz test
  polityki fokusu wszystkich kontrolek w Ustawieniach. Snap, przeciąganie nagłówka,
  Alt+Spacja/F4, zasobnik, Classic, 125/150% DPI, drugi monitor i autoukrywanie paska:
  **NOT TESTED** (właściciel).

- 2026-11-28 · UX-27 · [PR #102](https://github.com/9Erza/PlayTape/pull/102) · Biblioteka:
  tryb zaznaczania (przycisk + Ctrl+klik), pasek akcji zbiorczych, ulubione jednym zapisem
  indeksu, kopiowanie plików zaznaczonych klipów, przenoszenie do Kosza z planem, który
  pomija brakujące pliki i te, których Kosz nie przyjmie; filtr i pozycja pozostają.
  Testy: 320 klipów, brak plików, mieszane ulubione, 300-elementowy plan usuwania.
  `agent-check.ps1 -Tour` GREEN (36 PNG, w tym `clips-selected`); testy 0 FAIL, locale OK.
  Rzeczywisty Kosz przy 300 plikach, 125% DPI i praca na dysku sieciowym:
  **NOT TESTED** (właściciel).

- 2026-11-28 · UX-26 · [PR #101](https://github.com/9Erza/PlayTape/pull/101) · Odzyskiwanie
  po błędzie eksportu: klasyfikacja przyczyn (brak pliku, brak praw, pełny dysk, enkoder,
  ffmpeg, pusty wynik), komunikat o nieudanym kroku i następnym ruchu, przycisk „Spróbuj
  ponownie” dla powtarzalnych przypadków (z automatycznym enkoderem programowym), zapis
  atomowy z zachowaniem poprzedniego pliku, sprzątanie plików tymczasowych. Testy logiki
  i usługi na katalogu tymczasowym. `agent-check.ps1 -Tour` GREEN (34 PNG); testy 0 FAIL,
  locale OK. Rzeczywisty pełny dysk, odłączony dysk sieciowy i enkoder sprzętowy:
  **NOT TESTED** (właściciel).

- 2026-11-28 · UX-22c / ST-01 / ST-02 · [PR #100](https://github.com/9Erza/PlayTape/pull/100) ·
  Studio: krótkie etykiety przekształceń i miksera z pełnymi podpowiedziami, skrócone nazwy
  kanałów (Gra / Mikrofon / System), profil bez zduplikowanej nazwy sceny, pełna nazwa profilu
  w podpowiedzi, miksujące się etykiety przy 1280×720. Szybki kafelek „Tekst” obsługuje
  `text_gdiplus_v3/v2/v1`; zmiana nazwy na tę samą nie zapisuje sceny (testy logiki).
  Licznik miksera 25 Hz działa tylko, gdy Studio jest widoczne i mikser rozwinięty.
  `agent-check.ps1 -Tour` GREEN (34 PNG, 1280/1920, maximize/restore PASS); testy 0 FAIL,
  locale OK. Tworzenie/zmiana nazwy źródła w OBS, fokus, blokada, kolejność i ponowne
  otwarcie profilu: **NOT TESTED** (właściciel).

- 2026-11-28 · UX-22b · [PR #99](https://github.com/9Erza/PlayTape/pull/99) · Ustawienia Dźwięk:
  osobne karty gry / mikrofonu / systemu / ścieżek, głośność i wyciszenie dla każdego źródła,
  stan urządzenia, ostrzeżenie AU-02; wspólna kolumna formularza max 960 px. Test stanu
  mute/głośności systemu. `agent-check.ps1 -Tour` GREEN (34 PNG). 125% DPI i urządzenia
  audio: **NOT TESTED** (właściciel).

- 2026-11-28 · UX-22a · [PR #98](https://github.com/9Erza/PlayTape/pull/98) · Ustawienia
  Nagrywanie i Aplikacja: wspólna kolumna formularza max 960 px, pola max 480 px, folder
  nagrań i długość bufora przed enkoderem, podpowiedzi o momencie działania zmian.
  `agent-check.ps1 -Tour` GREEN (34 PNG, 1280/1920, maximize/restore PASS); testy 0 FAIL,
  locale OK. 125% DPI, EN i fokus klawiatury: **NOT TESTED** (właściciel).

- 2026-11-28 · UX-15 · [PR #106](https://github.com/9Erza/PlayTape/pull/106) · zwarta
  obsługa edytora, stale widoczna akcja eksportu i jawne akcje domyślne dialogów. Windows GREEN
  z 38 PNG i bez porażek. Automaty przechodzą Tab w czterech formularzach oraz w stopce,
  sprawdzają Enter i Esc w wybranych dialogach. Skale Qt 100/125/150/200% PASS dla geometrii.
  Drugi monitor, fizyczna zmiana DPI, Snap i autoukrywanie paska: **NOT TESTED**.
  Następna karta: UX-03.

- 2026-11-28 · UX-25 · [PR #97](https://github.com/9Erza/PlayTape/pull/97) · stopka projektu:
  wersja, stałe ikony GitHub i Buy Me a Coffee, kompaktowe menu; wspólne adresy i akcje,
  teksty PL/EN, zrzut `project_footer.png` w turze. WIN-01: natywny pasek tytułu w kolorze
  nagłówka, poprawne przywracanie okna i praca w obszarze roboczym (`window_geometry.txt` PASS).
  Skompilowane: **tak**, tura GREEN. Test właściciela DPI/Snap: **NOT TESTED**.

- 2026-11-28 · UX-25 · [PR #97](https://github.com/9Erza/PlayTape/pull/97) · dyskretna wersja,
  widoczne skróty do GitHuba i Buy Me a Coffee oraz menu projektu w stopce. Test akcji
  sprawdza oba adresy źródłowe i obecność ikon. Rozwinięta roadmapa i [prompt OpenCode](OPENCODE_HANDOFF.md)
  wskazują UX-22a jako następne zadanie.

- 2026-11-28 · WIN-01 · [PR #96](https://github.com/9Erza/PlayTape/pull/96) · natywny pasek
  okna w kolorze PlayTape i dopasowanie przywracanego okna do obszaru roboczego. Windows x64
  GREEN. Maksymalizacja przy obszarze 1920×1032 dała klienta 1920×1009 od y=23, a przywrócenie
  zwróciło poprzedni prostokąt. Przeciąganie, Snap i macierz monitorów/DPI pozostają w QA-01.

- 2026-11-28 · UX-20b · [PR #95](https://github.com/9Erza/PlayTape/pull/95) · pusty
  edytor pokazuje komunikat i powrót do biblioteki. Transport, oś i panel eksportu pojawiają się
  po otwarciu klipu. Test widgetu obejmuje stan przed otwarciem, w trakcie i po zamknięciu.

- 2026-11-28 · UX-21 · [PR #94](https://github.com/9Erza/PlayTape/pull/94) · równe kolumny galerii
  z miniaturami 16:9, zachowany punkt przewinięcia po odświeżeniu tych samych wyników i osobne
  stany pustej biblioteki, pustego wyniku oraz brakującego pliku. Skompilowane: **tak**, pełna
  tura GREEN. Testy geometrii, brakującego pliku i klikania filtrów Smart Clips / ręczne PASS.
  Pomiar dużej biblioteki zaplanowano w UX-23.

- 2026-11-28 · UX-20 · [PR #93](https://github.com/9Erza/PlayTape/pull/93) · edytor z podglądem,
  osią czasu i panelem zakresu oraz eksportu. Odtwarzanie zaznaczenia, dopasowanie osi, komunikaty,
  anulowanie i kopiowanie pliku w panelu. Skompilowane: **tak**. Test rozpoczęcia, anulowania i
  ponownego eksportu przez widget używa lokalnego klipu syntetycznego i sprawdza plik wynikowy.

- 2026-11-28 · UX-19 · [PR #92](https://github.com/9Erza/PlayTape/pull/92) · przebudowana
  nawigacja i ekran Przechwytywanie, równy układ paneli, ostatni klip 16:9, skala powtórki
  i akcje zależne od stanu bufora. Skompilowane: **tak**, pełna tura GREEN, test akcji widgetu PASS.
  Przebieg w grze: **NOT TESTED**. Następne etapy w [planie przebudowy](PREMIUM_REDESIGN.md).

- 2026-11-28 · BRAND-01 · [PR #91](https://github.com/9Erza/PlayTape/pull/91) · oficjalne logo w nagłówku,
  ikona w zasobach Windows i Qt, README ze zrzutem z klipem pokazowym i znakami na jasne i ciemne tło.
  Skompilowane: **tak**, `agent-check -Tour` GREEN, render README na GitHubie sprawdzony. Aktualny ZIP
  i instalator w `dist/0.19.0-branded/` przeszły `verify-package`. Sześć rozmiarów ICO w obu EXE porównano
  bajt w bajt ze źródłem. Suma pliku integracji CS2 nie zmieniła się podczas weryfikacji paczek.
- 2026-11-28 · WEB-01 · lokalna gałąź `codex/playtape-project-page` w repozytorium Erza Studio (commit `f021fa2`).
  Karta w sekcji narzędzi Windows, strona `/playtape/`, oficjalne logo i favicon.
  Sprawdzone desktop i mobile w EN/PL, przełączanie języka, nawigacja i powiększanie zrzutów. Status strony: lokalny podgląd.

- 2026-11-28 · UX-18 · [PR #90](https://github.com/9Erza/PlayTape/pull/90) · doszlifowane karty i filtr biblioteki,
  krótsze opcje w edytorze, osobny wiersz postępu eksportu i spójne nagłówki ustawień. Skompilowane: **tak**,
  `agent-check -Tour` GREEN, dodatkowe tury PL i EN z klipami demonstracyjnymi, test fokusu Tab.

- 2026-11-28 · D-01b2 · [PR #89](https://github.com/9Erza/PlayTape/pull/89) · rejestr EA app i Battle.net
  oraz walidacja pakietu Xbox względem konfiguracji wykonywalnej gry. Skompilowane: **tak**, `agent-check`
  GREEN, testy syntetyczne. Lokalny log EA app=0, Battle.net=0. Rzeczywiste gry: **NOT TESTED**.

- 2026-11-28 · A-01e · [PR #88](https://github.com/9Erza/PlayTape/pull/88) · wspólny arkusz QSS w zasobie Qt
  i jedna paleta. Studio i ostatni klip korzystają z selektorów. Skompilowane: **tak**, `agent-check -Tour`
  GREEN, zrzuty Studio i Gier identyczne przy 1280 i 1920 px.

- 2026-11-28 · A-01d3 · [PR #87](https://github.com/9Erza/PlayTape/pull/87) · akcje źródeł i przekształcenia
  w `StudioView`. Workspace ma 2 984 linie. Skompilowane: **tak**, `agent-check -Tour` GREEN,
  zrzuty Studio zgodne z bazowymi w obu rozmiarach. Akcje na źródle gry: **NOT TESTED**.

- 2026-11-28 · A-01d2 · [PR #86](https://github.com/9Erza/PlayTape/pull/86) · `StudioView` przejmuje płótno,
  pasek profili i panel źródeł. Workspace ma 3 425 linii. Skompilowane: **tak**, `agent-check -Tour` GREEN,
  PNG Studio identyczne w 1280×720 i 1920×1080. Przechwytywanie w grze: **NOT TESTED**.

- 2026-11-28 · L-09 · [PR #85](https://github.com/9Erza/PlayTape/pull/85) · podgląd na miniaturze wybiera klatkę
  z arkusza JPEG przygotowanego w tle. Zamknięcie widoku Klipy zatrzymuje kolejkę. Skompilowane: **tak**,
  `agent-check -Tour` GREEN, osobny zrzut podglądu i test generowania na syntetycznym klipie. FPS w grze: **NOT TESTED**.

- 2026-11-28 · UX-17 · [PR #84](https://github.com/9Erza/PlayTape/pull/84) · uproszczony ekran Gry, większa okładka
  ostatniego klipu i menu projektu pod przyciskiem wersji w stopce. Plan dalszego stylu (UX-18) i karty na erza.studio (WEB-01).
  Skompilowane: **tak**, `agent-check -Tour` GREEN. Zapis w grze: **NOT TESTED**.

- 2026-11-28 · REL-08 · [PR #83](https://github.com/9Erza/PlayTape/pull/83) · paczki `0.19.0` w `dist/0.19.0/`,
  bez ustawień z katalogu deweloperskiego. Próbna deinstalacja zachowuje plik integracji CS2 (SHA-256 bez zmian).
  Skompilowane: **tak**, `agent-check` GREEN, `verify-package` PASS. W grze: **NOT TESTED**.

- 2026-11-28 · UX-15a · [PR #82](https://github.com/9Erza/PlayTape/pull/82) · zawijanie opisów i komunikatów w Skrótach,
  widoczne akcje resetowania przy 1280 i 1920 px · skompilowane: **tak**, `agent-check -Tour` GREEN, test geometrii wiersza PASS.

- 2026-11-28 · SC-07 · PR #81 · po wyłączeniu Smart Clips (lub samego CS2) PlayTape usuwa swój plik
  `gamestate_integration_playtape.cfg` z katalogu cfg CS2 (inne pliki GSI zostają); deinstalator usuwa go z katalogu
  Steam z rejestru i z domyślnego `Program Files (x86)\Steam` · skompilowane: **tak**, `agent-check` GREEN, `ISCC /O-`
  kompiluje skrypt · deinstalacja na żywo: **NOT TESTED**

- 2026-11-28 · DEV-01 · PR #80 · zwykły build nie zawiera już „Doktora kompozycji” (przycisk w Studio, skrót
  `PlayTape.OpenDoctor`) ani 5 skrótów demo (`PlayTape.Demo*`), które było widać w ustawieniach skrótów OBS — są tylko
  w buildzie `-DPLAYTAPE_DEV_TOOLS=ON`. Build dev nie kompilował się od refaktoru A-01 (capture suite M4-F3 odwoływał się
  do usuniętych pól); capture suite (1 240 linii) i `run-capture-suite-supervised.ps1` usunięte — zrzuty robi
  `--ui-tour` · skompilowane: **tak** (zwykły i dev), `agent-check -Tour` GREEN

- 2026-11-28 · N-02 · PR #79 · `notify_capture_lost` podłączone: gdy przechwytywanie działało w tej sesji gry, a potem
  przechodzi w `CaptureFailed`, gracz dostaje dźwięk błędu, toast „Utracono obraz gry — powtórka może być czarna” i
  tray (raz na 60 s); gra, która nigdy się nie podłączyła, i zwykłe wyjście z gry nie dają powiadomienia. Przy okazji
  zlokalizowane „Gra w tle (Alt+Tab)” i „Oczekiwanie na uruchomienie gry” · skompilowane: **tak**, `agent-check` GREEN ·
  w grze: **NOT TESTED**

- 2026-11-28 · N-01 · PR #78 · nieudany zapis powtórki był „cichy” (`notify_replay_error` nigdy nie wołane): teraz
  `ReplayController::report_save_error()` po odrzuceniu zapisu, wyjątku OBS i timeoucie watchdoga → dźwięk błędu, toast
  nad grą (`PlayTape.Toast.SaveFailed`), tray (z debounce) · skompilowane: **tak**, `agent-check` GREEN (case 27) ·
  w grze: **NOT TESTED**

- 2026-11-28 · HANDOFF · PR #77 · przygotowanie do przejęcia pracy przez innego agenta: `scriptsgent-check.ps1 [-Tour]`
  (build + testy + logika + `check-locale --strict` + zrzuty, wynik GREEN/RED), sekcja „Quick start” i nowe pułapki w
  `AGENTS.md`, aktualna góra `STATUS.md` (lista NOT TESTED), lista „Next up” w `ROADMAP.md`, karty N-01, N-02, DEV-01,
  SC-07, UX-15a, REL-08 w `BACKLOG.md` · `agent-check.ps1 -Tour`: **GREEN**

- 2026-11-28 · CL-02 · PR #76 · sprzątanie repo: usunięte pozostałości CI OBS (`.github/actions`, `.github/scripts`,
  `.cirrus.yml`, `FUNDING.yml`) i dokumenty zasad projektu OBS (`COC.rst`, `COMMITMENT`, `CONTRIBUTING.md`,
  `SECURITY.md`) — lista w `UPSTREAM_STRATEGY.md`; raporty kamieni milowych M1A–M5F, REVIEW, SAFE_MODE_PROPOSAL,
  manifesty i stare zrzuty przeniesione do `docs/playtape/archive/` (linki poprawione); usunięte twarde ścieżki
  `C:\…\PlayTape-OBS` (skrypt capture suite, test AV1, `DEVELOPMENT.md`) — repo działa pod dowolną nazwą folderu ·
  skompilowane: **tak**, testy 0 FAIL

- 2026-11-28 · CL-01 · PR #75 · sprzątanie martwego kodu w `playtape-core` (−334 linie): 28 metod bez żadnego wywołania
  (m.in. `AudioManager::get_mic_device_name/set_system_audio_muted/apply_audio_mixers_routing`,
  `EncoderManager::find_encoder/is_encoder_available/can_safely_change_encoder`, liczniki `GameCatalog`, publiczne
  wrappery rotacji logów (rotacja działa wewnętrznie), `SingleInstanceManager::try_activate_existing_instance`, 4 nieużywane
  ikony, demo pustej biblioteki). Zostawione celowo: `CS2GameEventProvider::uninstall_gsi_config/is_gsi_config_installed`
  (potrzebne w SC-07). Znalezione przy okazji: `NotificationManager::notify_replay_error` i `notify_capture_lost` nigdy
  nie są wywoływane → nowe zadania N-01/N-02 · skompilowane: **tak**, testy 0 FAIL

- 2026-11-28 · I-01k · PR #74 · ~50 polskich tekstów bez ogonków („Edytuj”, „Anuluj”, „Wycisz”, „Typ: … • Pozycja: …”,
  „Enkoder wideo: …”, przyciski dodawania źródeł, karta ostatniego klipu, smok w LoL), których `--strict` nie widział,
  przez `tr_text`/`core_text_arg`; usunięte fałszywe teksty startowe („Game Title”, „PID: 1234 • steam_app”); nowy
  `scripts/check-ui-literals.py` (raport literałów w wywołaniach UI bez `tr_text`, zostały nazwy marek/jednostki) ·
  skompilowane: **tak**, testy 0 FAIL

- 2026-11-28 · UX-13 · PR #73 · nowy skrót „Oznacz moment” (domyślnie Ctrl+F8, toast w grze). Znaczniki są tylko
  w pamięci i znikają, gdy są starsze niż bufor + 30 s (prywatność). Przy zapisie powtórki najnowszy znacznik z okna
  klipu staje się znacznikiem na osi edytora (`highlight_marker_sec`, ten sam co w Smart Clips); działa też dla
  krótkiego klipu z UX-07a. Logika `logic/bookmarks.hpp` (testy) + test kontrolera (case 26). Przy okazji opis
  „Zapisz powtórkę” na stronie skrótów pokazuje prawdziwą długość bufora · skompilowane: **tak**, testy 0 FAIL ·
  w grze: **NOT TESTED**

- 2026-11-28 · UX-14a · PR #72 · `--ui-tour` renderuje poza ekranem i zapisuje dialogi osiągalne w zwykłym użyciu
  (`dialog_*.png`, kopie w `screenshots/ux14_dialog_*.png`). Przegląd znalazł: (1) „Data kompilacji: 1 1” — OBS
  buduje z `/Brepro`, więc `__DATE__` to „1”; (2) commit w „O programie” był z ostatniego uruchomienia CMake, nie
  z budowanego kodu. Teraz `cmake/gitinfo.cmake` generuje `playtape_gitinfo.h` przy każdym buildzie (przepisuje tylko
  przy zmianie), pokazujemy datę commita („Data wersji”); (3) regresja z PR #71: komentarz `PT_NO_LOC` w środku
  wyrażenia wyciął stan ogólny z raportu diagnostyki — naprawione. W dialogach brak śladów OBS poza uczciwą
  atrybucją licencji · skompilowane: **tak**, testy 0 FAIL

- 2026-11-28 · I-01j · PR #71 · komunikaty z `core/` (statusy audio, przechwytywania, Smart Clips, nazwy zdarzeń CS2/LoL,
  diagnostyka, błędy zapisu/aktualizacji) przez nowe `core::core_text` / `core_text_arg` (klucze EN/PL); nazwy scen OBS
  i tekst raportu diagnostycznego oznaczone `PT_NO_LOC`; usunięty nieużywany `video_codec_to_display_name`.
  **`check-locale.py --strict` → 0** — I-01 zamknięte po stronie kodu, CI uruchamia `--strict` · skompilowane: **tak**,
  testy 0 FAIL · przełączenie OBS na English: **NOT TESTED**

- 2026-11-28 · I-01i · PR #70 · lokalizacja dialogów (O programie — `tr()` nic nie robił, brak źródeł, szczegóły awarii,
  usuwanie klipu, eksport diagnostyki), rejestratora skrótów, błędów odtwarzacza i widoku Studio (podgląd, źródła);
  `check-locale --strict` pomija narzędzia dev (`capture_suite`, „doktor kompozycji”, linie `PT_DEV_ONLY`); w `frontend/`
  zostało **0** twardych polskich tekstów; nowy wpis DEV-01 (doktor kompozycji tylko w buildzie dev) · skompilowane:
  **tak**, testy 0 FAIL

- 2026-11-28 · I-01h · PR #69 · lokalizacja miksera audio (36 tekstów), karty klipu, odtwarzacza, stanów demo biblioteki
  (używają tych samych kluczy co prawdziwe), kanału aktualizacji; usunięty fałszywy tekst „Bufor RAM: Aktywny • 60 sekund”
  w widoku Gier; nowy tryb `check-locale.py --strict` / `--strict-report` (twarde polskie literały poza fallbackami
  `tr_text`, logami i kodem dev) — zostało **159** (głównie komunikaty z `core/`) · skompilowane: **tak**, testy 0 FAIL

- 2026-11-28 · UX-07b · PR #68 · Ustawienia → Nagrywanie → „Maksymalny rozmiar biblioteki” (0 = bez limitu, domyślnie).
  Po zapisie powtórki, gdy biblioteka przekracza limit, najstarsze klipy (bez ulubionych i bez właśnie zapisanego)
  idą do Kosza (`logic::plan_library_cleanup`). Zabezpieczenie zasady 5: przed przeniesieniem sprawdzamy w rejestrze
  BitBucket, że wolumen ma Kosz, „usuwaj natychmiast” jest wyłączone i plik się w nim zmieści — inaczej klip zostaje
  (Windows przy `FOF_NOCONFIRMATION` po cichu kasuje na stałe pliki, które nie mieszczą się w Koszu). Podgląd na żywo:
  ile klipów i GB trafi do Kosza; dopisek w powiadomieniu po zapisie · skompilowane: **tak**, testy 0 FAIL (logika +
  plan z indeksu, tryb testowy nic nie przenosi) · realne przeniesienie do Kosza: **NOT TESTED**

- 2026-11-28 · L-02b · PR #67 · (1) nowa opcja Ustawienia → Nagrywanie „Zapisuj klipy w osobnym folderze dla każdej
  gry” (domyślnie wył.): po zapisie klip trafia do `<folder nagrań>/<gra>/`, biblioteka skanuje podfoldery (jeden
  poziom) i bierze nazwę gry z folderu; (2) **błąd znaleziony przy okazji:** indeks zapisywał ręcznie wybrany podzbiór
  pól, więc dane Smart Clips (zdarzenie, znacznik momentu) znikały po każdym restarcie — teraz `to_json`/`from_json`;
  (3) zapis indeksu przez `QSaveFile` (stary kod usuwał indeks przed zmianą nazwy pliku tymczasowego) i pod mutexem;
  (4) „Inne nagrania” nie jest już zapisywane w danych: pusta nazwa gry + klucz `PlayTape.Clips.OtherGame`, osobna
  pozycja filtra, migracja starych wpisów przy wczytaniu; (5) deadlock-safe `shutdown()` · skompilowane: **tak**, testy
  0 FAIL (test 15: restart, migracja, podfoldery, atomowy zapis); `--ui-tour`: indeks dev zmigrowany (v2) · przeniesienie
  do folderu gry po zapisie w grze: **NOT TESTED**

- 2026-11-28 · ED-01c · PR #66 · oś czasu edytora: Ctrl+kółko przybliża wokół kursora (min. 2 s widoku), kółko przewija
  przybliżoną oś, cienki pasek na linijce pokazuje widoczny fragment, odtwarzanie przewija widok za głowicą, linijka
  dobiera odstęp znaczników (1 s … 30 min) tak, by etykiety się nie nakładały; nowy klip startuje bez zoomu.
  Logika w `logic/timeline_view.hpp` (testy) + test widgetu (syntetyczne zdarzenia kółka/kliknięcia w procesie testów);
  podpowiedź skrótów EN/PL · skompilowane: **tak**, testy 0 FAIL · test myszą u właściciela: **NOT TESTED**

- 2026-11-28 · ED-03 (nowy błąd) · PR #65 · pasek klatek na osi czasu edytora nigdy się nie generował: `QString::arg()`
  zjadał `%01` z wzorca `frame_%%01d.jpg`, więc ffmpeg pisał pod nieprawidłową nazwę (błąd „Error muxing a packet”
  w każdym logu). Teraz jedno wywołanie ffmpeg z 8 osobnymi seekami (środek każdego kafelka,
  `logic::filmstrip_seek_times`), 0,7–1,7 s niezależnie od długości klipu, zawsze 8 klatek; `--ui-tour` czeka 3 s na
  edytorze · skompilowane: **tak**, testy 0 FAIL; zrzut `--ui-tour` pokazuje klatki na osi

- 2026-11-28 · L-01 · PR #64 · `scan_directory` nie uruchamia już ffprobe synchronicznie dla każdego nowego pliku
  (przy dużym folderze UI stało sekundami): wpisy powstają od razu z rozmiaru/daty, ffprobe działa w tle jako
  asynchroniczny `QProcess` (max 2 naraz, limit 10 s), indeks zapisuje się i widok odświeża partiami co 500 ms;
  miniatura czeka na długość klipu (kadr z 40 %); wpisy bez długości z przerwanego uruchomienia są doczytywane ·
  skompilowane: **tak**, testy 0 FAIL (200 plików: `scan_directory` 22 ms; prawdziwy ffprobe na wygenerowanym
  klipie: 2 s, 320×240) · test właściciela na folderze ≥ 300 klipów: **NOT TESTED**

- 2026-11-28 · D-01b1 · PR #62 (+ docs PR #63) · katalog gier czyta też GOG (`HKLM\SOFTWARE\WOW6432Node\GOG.com\Games`:
  nazwa, folder, exe) i Ubisoft Connect (`...\Ubisoft\Launcher\Installs`: folder → nazwa z ostatniego członu,
  `logic::name_from_install_dir` z testem); dopasowanie po folderze instalacji lub exe; nowe `GameSource::Gog/Ubisoft` +
  klucze EN/PL · skompilowane: **tak**, testy 0 FAIL; na Eryk-PC rejestr nie ma gier GOG/Ubisoft (log: 0 tytułów), więc
  wykrywanie **NOT TESTED**

- 2026-11-28 · D-01a · PR #61 · wykrywanie gier spoza katalogu: nieznana aplikacja, której okno bez paska tytułu pokrywa
  cały monitor (`logic::covers_monitor` + `WS_CAPTION`), jest zapamiętywana; widok Gier pyta „<nazwa> działał na pełnym
  ekranie. Czy to gra?” z przyciskami „To gra — nagrywaj” (dopisuje do `Config.user_games`, od razu startuje sesję) i
  „Nigdy nie nagrywaj” (`Config.never_record_exes` → wykluczenie). Obie listy ładowane do katalogu przy starcie. Bez
  odczytu pamięci procesu (anti-cheat) · skompilowane: **tak**, testy 0 FAIL (logika list i prostokątów, rozpoznanie gry
  z configu), `--ui-tour` OK · test właściciela: gra spoza Steam/Epic na pełnym ekranie → pytanie → nagrywanie **NOT TESTED**

- 2026-11-28 · UX-11 · PR #60 · nagłówek: pigułki stanu miały inline'owe style bez zaokrągleń i paddingu, przez co były
  wysokimi prostokątami na całą wysokość paska — teraz 28 px, wyśrodkowane, z zachowanym kształtem we wszystkich stanach;
  pigułka gry widoczna tylko gdy gra działa; osobna odznaka skrótu ukryta (skrót jest na przycisku „Zapisz powtórkę”) ·
  skompilowane: **tak**, testy 0 FAIL, `--ui-tour` OK, zrzut `screenshots/2026-11-28_header_ux11.png` · test
  właściciela: nagłówek w trakcie gry **NOT TESTED**

- 2026-11-28 · I-01g · PR #59 · powiadomienia w zasobniku (zapis, Smart Clip, błąd, mało miejsca, utrata przechwytywania)
  przez `tr_text` zamiast `tr()` (`PlayTape.Notif.*` EN/PL) · skompilowane: **tak**, testy 0 FAIL, `check-locale` OK

- 2026-11-28 · I-01f · PR #58 · `playtape_workspace.cpp`: ~38 napisów głównego okna (menu ⋮, nawigacja i tytuły stron
  Ustawień, stan obrazu, komunikaty zapisu/eksportu) przez `tr_text` (`PlayTape.Ws.*`); stan obrazu nie pokazuje już
  stałego „[1920x1080]”. Napisy Studio (ukryte, zawiera nieprawdziwe „DIRECTX 12 HOOK”/„KLATKA: 1420”) zostają do I-01 ·
  skompilowane: **tak**, testy 0 FAIL, `check-locale` OK, `--ui-tour` OK

- 2026-11-28 · I-01e · PR #57 · strony Ustawień Aplikacja, Aktualizacje i diagnostyka, Smart Clips, Skróty: ~30 napisów i
  komunikatów przez `tr_text` (`PlayTape.App.*`, `PlayTape.Diag.*`, `PlayTape.Smart.*`) EN/PL · skompilowane: **tak**,
  testy 0 FAIL, `check-locale` OK, `--ui-tour` OK

- 2026-11-28 · I-01d · PR #56 · edytor klipów (34 napisy) i menu zasobnika (21) używały `tr()` Qt, które bez plików .qm
  niczego nie tłumaczy — teraz `tr_text` z kluczami `PlayTape.Editor.*`/`PlayTape.Tray.*` EN/PL. Menu tray nie pokazuje już
  zmyślonego „Aktywny (1080p60)” ani „(Alt+0)” · skompilowane: **tak**, testy 0 FAIL, `check-locale` OK, `--ui-tour` OK

- 2026-11-28 · UX-16b · PR #55 · widok Gier: zawężone style kart wskazówek i bannera stanu przechwytywania (`#objectName`),
  ikony/tytuły/opisy nie mają już osobnych ramek · skompilowane: **tak**, testy 0 FAIL, `--ui-tour` OK

- 2026-11-28 · I-01c · PR #54 · widok Gier i karta „Ostatnio zapisana powtórka”: ~30 napisów przez `tr_text`
  (`PlayTape.Games.*`, `PlayTape.Recent.*` EN/PL); usunięte zmyślone „64-bit Direct3D 11/12” przy procesie gry i „Alt+0”
  na sztywno w podpowiedzi karty (prawdziwy skrót) · skompilowane: **tak**, testy 0 FAIL, `check-locale` OK, `--ui-tour` OK

- 2026-11-28 · I-01b · PR #53 · strona Ustawienia → Nagrywanie: ~40 napisów (etykiety, pozycje combo, komunikaty,
  okno restartu bufora) przez `tr_text`, klucze `PlayTape.Rec.*` EN/PL · skompilowane: **tak**, testy 0 FAIL,
  `check-locale` OK, `--ui-tour` OK (polski wygląd bez zmian) · test właściciela: wersja angielska **NOT TESTED**

- 2026-11-28 · I-01a · PR #52 · biblioteka klipów: ~35 napisów przez `tr_text` (wykorzystane istniejące, wcześniej nieużywane
  klucze `PlayTape.Clips.*` + nowe EN/PL); pusty stan pokazywał na sztywno „(Alt+0)” — teraz prawdziwy skrót zapisu
  lub wersja bez skrótu · skompilowane: **tak**, testy 0 FAIL, `check-locale` OK, `--ui-tour` OK · test właściciela:
  OBS w języku angielskim → biblioteka po angielsku **NOT TESTED**

- 2026-11-28 · L-08c · PR #51 · `frontend/game_icon_cache.*`: przy zapisie klipu w grze ikona z jej .exe
  (`QFileIconProvider`) trafia do `thumbnails/game_icons/<gra>.png`; karty klipów pokazują ją przy nazwie gry · skompilowane:
  **tak**, testy 0 FAIL; `--ui-tour` z ikoną CS2 wstawioną ręcznie do cache portable: ikona widoczna na karcie ·
  test właściciela: ikona pojawia się po zapisaniu klipu w nowej grze **NOT TESTED**

- 2026-11-28 · P-03 · PR #50 · `scripts/measure-idle.ps1`: uruchamia PlayTape (`--portable --multi`), mierzy czas do
  okna, po 10 s próbkuje przez N s pamięć prywatną, working set, wątki i CPU; zapis Markdown, bez interpretacji.
  **Pomiar 2026-11-28 (Eryk-PC, Ryzen 7 7800X3D, build RelWithDebInfo z main po PR #49, bez gry, 30 s):** okno po
  1431 ms; pamięć prywatna 265 MB, working set 230 MB, 43–47 wątków, CPU 0,55 % wszystkich rdzeni (w tym czasie był
  otwarty kreator pierwszego uruchomienia). Pomiar w zasobniku: **NOT TESTED**

- 2026-11-28 · UX-07a · PR #49 · nowy skrót „Zapisz krótki klip” (domyślnie Shift+F8, `short_clip_seconds`=30): zapis
  całego bufora, potem `frontend/short_clip_trimmer.*` wycina ostatnie N s przez stream copy (własny proces ffmpeg, nie
  koliduje z eksportem w edytorze), rejestruje krótki klip, a pełny oryginał trafia do **Kosza** dopiero po udanym
  cięciu; przy błędzie zostaje pełny klip. `logic::short_clip_range` (testy) · skompilowane: **tak**, testy 0 FAIL, logic
  PASS; ręcznie: to samo polecenie ffmpeg na klipie 56 s → 31,0 s (cięcie na klatce kluczowej) · test właściciela:
  Shift+F8 w grze **NOT TESTED**

- 2026-11-28 · L-02a · PR #48 · po zapisie klipu w trakcie gry plik dostaje nazwę „<gra> RRRR-MM-DD GG-mm-ss.mp4”
  (`logic::clip_base_name`/`sanitize_file_component`: znaki niedozwolone w Windows usuwane, max 80 znaków, UTF-8
  zachowane; testy), przy kolizji „ (2)”; gdy plik jest zablokowany, zostaje nazwa OBS. Ścieżka aktualizowana w
  `ReplayController` przed Smart Clips i indeksem. Przełącznik w Ustawienia → Nagrywanie (domyślnie wł.) · skompilowane:
  **tak**, testy 0 FAIL, logic PASS, `--ui-tour` OK · test właściciela: zapis w grze → nazwa pliku z grą **NOT TESTED**

- 2026-11-28 · L-06 + ED-02 · PR #47 · edytor: presety „Discord (do 10 MB)” i „Discord Nitro / WhatsApp (do 50 MB)” —
  `logic::plan_share_export` (testy) liczy bitrate z długości zakresu (zapas 8 %, audio 128 kb/s), przy niskim bitrate
  skaluje do 720p, za długi klip → komunikat „skróć do ok. N s”; eksport H.264 z `-maxrate/-bufsize`. Po eksporcie
  przycisk „Kopiuj plik (wklej w Discordzie)” · skompilowane: **tak**, testy 0 FAIL, logic PASS; ręcznie uruchomione to
  samo polecenie ffmpeg (h264_amf, 56 s klipu 1440p → 5,4 MB < 10 MB) · test właściciela: eksport z UI i wysłanie na
  Discord **NOT TESTED**

- 2026-11-28 · ED-01b · PR #46 · edytor: linia zakresu „IN → OUT • długość • rozmiar ok. N MB” (szacunek proporcjonalny do
  zakresu, `logic::estimate_trimmed_bytes`, test), krótszy tekst mieści się w 1280 px, klucze EN/PL. Zoom osi → ED-01c ·
  skompilowane: **tak**, testy 0 FAIL, logic PASS; `--ui-tour` OK · test właściciela: nie wymaga

- 2026-11-28 · L-08b · PR #45 · biblioteka klipów: przy sortowaniu po dacie siatka ma nagłówki sekcji „Dziś”, „Wczoraj”,
  „Ostatnie 7 dni”, „Ostatnie 30 dni”, „Wcześniej” (`logic::date_group_for_days_ago`, test). `--ui-tour` złapał crash
  przy pierwszej wersji (nagłówki kasowane przez `clear_grid_layout`, potem `deleteLater` na wiszącym wskaźniku) —
  naprawione przez `QPointer` przed scaleniem · skompilowane: **tak**, testy 0 FAIL, logic PASS; `--ui-tour` przechodzi,
  zrzut `screenshots/2026-11-28_clips_1920_groups.png` · test właściciela: nie wymaga

- 2026-11-28 · REL-04b · PR #44 · usunięte (audyt U-2): `verify_package_authenticity` (przepuszczała tokeny
  `SIG_PLAYTAPE_*` i dowolnego podpisanego wydawcę), `validate_zip_structure`, `prepare_portable_update`,
  `rollback_portable_update`, lokalne `check_for_updates` i przycisk „Aktualizuj teraz” (−~240 linii, bez `wintrust`).
  Zostały `parse_manifest`, `verify_file_sha256`, `can_apply_update` (z testami) · skompilowane: **tak**, testy 0 FAIL ·
  test właściciela: nie wymaga

- 2026-11-28 · REL-04c · PR #43 · w rundir/paczce brakowało backendu TLS Qt (`tls/qschannelbackend.dll`), więc każde HTTPS
  z PlayTape kończyłoby się błędem. CMake kopiuje `Qt6::QSchannelBackendPlugin` do `bin/64bit/tls` po buildzie pluginu,
  `package-portable.ps1` pakuje katalog `tls`. Sprawdzone: przy włączonym sprawdzaniu (tymczasowo w configu portable,
  przywrócony) log pokazuje odpowiedź GitHuba HTTP 404 (repo prywatne) — połączenie TLS działa · test właściciela:
  paczka portable zawiera `bin4bit	ls` **NOT TESTED** (nie budowałem paczki)

- 2026-11-28 · REL-04 · PR #42 · aktualizacje = tylko powiadomienie (DEC-6): `core/release_check.*` pyta GitHub Releases
  (`releases/latest`, `QNetworkAccessManager`, timeout 10 s, ogólny User-Agent), porównuje wersję i pokazuje link do strony
  wydania; nic nie pobiera ani nie instaluje. Ustawienia → Aktualizacje: przełącznik „Sprawdzaj przy starcie (raz
  dziennie)” **domyślnie wyłączony**, przycisk „Sprawdź aktualizacje”, „Otwórz stronę wydania”; ukryty wybór kanału i
  przycisk instalacji; status startowy „nie sprawdzano” zamiast nieprawdziwego „aplikacja jest aktualna”. `PRIVACY.md`
  zaktualizowane · skompilowane: **tak**, testy 0 FAIL (parser + tagi) · zapytanie sieciowe **NOT TESTED** (repo
  prywatne zwraca 404 → komunikat „brak publicznego wydania”). Usunięcie martwego instalatora: REL-04b

- 2026-11-28 · UX-02 · PR #41 · kreator pierwszego uruchomienia (`frontend/first_run_wizard.*`): 1) skrót zapisu z
  wykrywaniem kolizji, 2) mikrofon (urządzenie) i dźwięk systemu z ostrzeżeniem o podwójnym dźwięku, 3) folder klipów i
  długość bufora, 4) jakość Lekka/Standard/Wysoka (`logic::preset_output`, testy) w H.264 (DEC-1). Kreator tylko zbiera
  wybory; workspace stosuje je przez `HotkeyManager`, `AudioManager` i `RecordingSettingsPage::apply_quick_preset` (ta
  sama ścieżka co „Zastosuj”, z R-06). Flaga `first_run_completed`; pokazuje się raz (także obecnym użytkownikom przy
  następnym starcie), „Pomiń” niczego nie zmienia; ponowne uruchomienie: Ustawienia → Aplikacja. `--ui-tour` zapisuje
  4 strony kreatora · skompilowane: **tak**, testy 0 FAIL, logic PASS; zrzuty `screenshots/2026-11-28_wizard_*.png` ·
  test właściciela: przejście kreatora i zastosowane ustawienia **NOT TESTED** (lista w `MANUAL_TEST_CHECKLIST.md`)

- 2026-11-28 · UX-12 · PR #40 · `frontend/overlay_toast.*`: po zapisie klipu mały komunikat „✓ Klip zapisany · 120 s · gra”
  w prawym górnym rogu monitora z aktywnym oknem (gra), 2,5 s + wygaszenie; okno `Tool | StaysOnTop |
  WindowDoesNotAcceptFocus | WindowTransparentForInput`, `WA_ShowWithoutActivating` — nie zabiera fokusu ani kliknięć.
  W grach exclusive fullscreen Windows go nie pokaże (zostaje dźwięk UX-01). Przełącznik `ingame_toast_enabled`
  (domyślnie wł.) w Ustawienia → Aplikacja; `--ui-tour` zapisuje też `toast.png` · skompilowane: **tak**, testy 0 FAIL ·
  test właściciela: widoczność w grze bez-ramkowej i brak utraty fokusu **NOT TESTED**

- 2026-11-28 · S-01 · PR #39 · podsumowanie sesji: `NotificationManager` liczy klipy (ręczne i Smart Clips) i ich rozmiar w
  trakcie sesji gry; po `GameExited`, gdy był co najmniej jeden klip, powiadomienie „PlayTape — koniec sesji: CS2 /
  1 h 12 min · 4 klipy (180 MB)”, kliknięcie otwiera Klipy. Polskie formy liczby (`logic::polish_plural`), długość i
  rozmiar w `logic/session_summary.hpp` (testy) · skompilowane: **tak**, testy 0 FAIL, logic PASS · test właściciela:
  powiadomienie po wyjściu z gry z zapisanymi klipami **NOT TESTED**

- 2026-11-28 · UX-16 · PR #38 · dokończenie UX-10: 9 kolejnych niezawężonych arkuszy kontenerów (panel sterowania i eksportu
  w edytorze, „O programie”, okno usuwania klipu, pasek Studio, karta ostatniego klipu) dostało selektor `#objectName`;
  przyciski edytora o stałym rozmiarze mają `padding: 0`, żeby „-5s”/„[<” się mieściły · skompilowane: **tak**, testy 0
  FAIL; `--ui-tour`: edytor bez ramek wokół etykiet, przyciski czytelne · test właściciela: nie wymaga

- 2026-11-28 · UX-06 · PR #37 · przycisk „Klasyczny OBS” w nawigacji widoczny tylko w trybie zaawansowanym (ten sam
  przełącznik co Studio, opis zaktualizowany EN/PL); przełączenie interfejsu nadal w Ustawienia → Aplikacja ·
  skompilowane: **tak**, testy 0 FAIL; `--ui-tour`: nawigacja bez „Klasyczny OBS”, zrzut
  `screenshots/2026-11-28_games_1280_after_ux06.png` · test właściciela: nie wymaga

- 2026-11-28 · T-06 · PR #35 (+ docs PR #36) · `PlayTape.exe --portable --multi --ui-tour <folder>`: przełącza Gry,
  Klipy, 6 stron Ustawień i edytor w 1280×720 i 1920×1080, zapisuje 18 PNG okna (`QWidget::grab`) i zamyka aplikację
  przez `TrayManager::request_exit` (czyste wyjście). Opis w `DEVELOPMENT.md` §4a i `AGENTS.md` · skompilowane: **tak**,
  testy 0 FAIL; uruchomione: 18 plików, kod wyjścia 0 · test właściciela: nie wymaga

- 2026-11-28 · ED-01a · PR #34 · edytor klipów: J/K/L (−5 s / pauza / odtwórz), `,` `.` = klatka wstecz/naprzód (długość
  klatki z FPS klipu), przyciski edytora nie przejmują fokusu (wcześniej po kliknięciu przycisku Spacja „klikała” go
  ponownie zamiast pauzować), legenda skrótów pod osią czasu (EN/PL) · skompilowane: **tak**, testy 0 FAIL ·
  test w aplikacji: **NOT TESTED** (nie udało się bezpiecznie wysłać klawiszy do okna) · test właściciela: skróty w edytorze

- 2026-11-28 · T-05b · PR #33 · `check-locale.py` zgłasza klucze zdefiniowane dwa razy w jednym pliku (exit 1);
  usunięte 5 duplikatów `PlayTape.Clips.*` w EN i PL (zostały nowsze wartości: „Przenieś do Kosza”, puste stany
  dla filtrów) · sprawdzone: skrypt wykrywa duplikat w pliku testowym, w repo 0 duplikatów

- 2026-11-28 · L-10 · PR #32 · karta klipu: „Kopiuj plik” (plik w schowku jako CF_HDROP → Ctrl+V w Discordzie wysyła klip,
  w Eksploratorze kopiuje), przeciąganie karty do innej aplikacji, dwuklik = odtwórz, prawy przycisk = menu; menu
  przetłumaczone (klucze EN/PL) i w kolorach motywu · skompilowane: **tak**, testy 0 FAIL; sprawdzone w aplikacji:
  menu otwiera się prawym przyciskiem, po „Kopiuj plik” schowek zawiera plik klipu · test właściciela: wklejenie w
  Discordzie i przeciąganie **NOT TESTED**. Nowa karta T-05b (zduplikowane klucze lokalizacji)

- 2026-11-28 · L-08a · PR #31 · siatka klipów: liczba kolumn i odstęp liczone z szerokości (`logic::fit_grid`, test),
  siatka wyśrodkowana — koniec pustego pasa po prawej · skompilowane: **tak**, testy 0 FAIL, logic PASS; zrzut OK ·
  test właściciela: nie wymaga. Reszta L-08 (grupy, ikony gier) jako L-08b

- 2026-11-28 · L-07 · PR #30 · biblioteka: metadane klipu bez zmyśleń (brak ffprobe → nieznane, a nie „1080p60 • AV1 •
  60 s”; karta „Ostatni klip” nie pokazuje już stałych „0:30 / 1080p60 AV1 / CS2”), `ClipMetadata::quality_badge()` z
  testem; miniatury z ~40% długości (`thumbnail=30`, zachowane proporcje) zamiast czarnej 1. sekundy, kolejka max 2
  procesów ffmpeg, regeneracja gdy plik miniatury zniknął; ffmpeg/ffprobe szukane obok exe lub w `.deps` w górę drzewa
  (usunięta zahardkodowana ścieżka `C:/1_eryk_prywatne/...`). Gry starych klipów („Inne nagrania”) nie da się odtworzyć —
  nowe klipy dostają grę przy zapisie · skompilowane: **tak**, testy 0 FAIL; zrzut: `screenshots/2026-11-28_clips_after_l07.png`
  (36/37 miniatur wygenerowanych w ~15 s) · test właściciela: nie wymaga

- 2026-11-28 · AU-03 · PR #29 · migracja AU-01 powtarzała się, bo kolekcja scen OBS (kanały 1–6) zapisuje się tylko
  przy czystym zamknięciu; teraz po migracji `obs_frontend_save()` (raz, z opóźnieniem 1 s). Źródła audio PlayTape
  (gra/mikrofon/system) są tworzone jako **prywatne**, więc nie trafiają już do kolekcji scen i OBS nie odtwarza ich
  przy starcie jako sierot o tych samych nazwach; zapisane wcześniej publiczne kopie są usuwane po nazwie.
  Zweryfikowane w logach dwóch kolejnych uruchomień (`--portable`): pierwsze migruje i zapisuje, drugie już nie.
  Zostaje kosmetyczny wpis „WASAPI: Device '' failed” dla źródła gry bez gry · skompilowane: **tak**, testy 0 FAIL
  (brak testu jednostkowego — kod wymaga działającego OBS) · test właściciela: mikrofon/dźwięk gry w klipie
  **NOT TESTED**; w trybie „Klasyczny OBS” źródła PlayTape nie pojawiają się w mikserze OBS (zamierzone)

- 2026-11-28 · UX-10 · PR #28 · przyczyna „płaskiego” wyglądu: niezawężone `setStyleSheet("background-color: …")` na
  widokach (Gry, Ustawienia, Studio, Biblioteka, scroll area) kaskadowały na **wszystkie** dzieci i nadpisywały
  klasy motywu — przyciski wyglądały jak tekst, karty nie miały tła. Arkusze zawężone selektorem `#objectName`
  (+ `WA_StyledBackground`), usunięte 21 inline'owych stylów samego paddingu na przyciskach z klasą, zawężone
  style bannerów (ramki wokół etykiet znikły); banner awarii: jedna linia, „Pokaż szczegóły” + ✕ (folder awarii
  jest w oknie szczegółów) · skompilowane: **tak**, testy 0 FAIL, `check-locale` OK; zrzuty przed/po:
  `docs/playtape/screenshots/2026-11-28_*` · test właściciela: nie wymaga (wygląd)

- 2026-11-28 · R-09 · PR #27 · strona Nagrywanie wczytuje bieżące ustawienia OBS (`load_from_obs()`):
  rozdzielczość wyjściowa (dodaje pozycję „bieżąca”, gdy nie jest standardowa), FPS (`logic::obs_fps_from_config`
  dla FPSType 0/1/2, z testem), tryb jakości (Simple „Stream” = CBR) i długość bufora `RecRBTime`. Wcześniej
  pola zawsze startowały od 1080p/60/CQP i „Zastosuj” po cichu nadpisywało ustawienia. Bitrate CBR nadal
  liczony automatycznie (osobna sprawa) · skompilowane: **tak**, testy 0 FAIL, logic PASS, `check-locale` OK;
  zrzut: profil portable pokazuje 2560×1440 (bieżąca), AV1, 120 s · test właściciela: „Zastosuj” bez zmian nie
  zmienia `basic.ini` **NOT TESTED**

- 2026-11-28 · UX-09 · PR #26 · jeden stan bufora dla nagłówka i widoku Gier (`logic/replay_status.hpp` z testem,
  `frontend/replay_status_text.hpp`): „Czeka na grę”, „Nagrywa w tle — ostatnie N s”, „Zapisywanie…”,
  „Bufor wyłączony — włącz: <skrót przełącznika>”. Usunięte błędne „Uruchom klawiszem F8” (F8 to zapis),
  literały „F8”/„60s”, nawiasy w odznace skrótu; odznaka „Auto-replay włączony/wyłączony” zamiast stałego
  tekstu; brak skrótu → bez pustych nawiasów · skompilowane: **tak**, testy 0 FAIL, logic PASS, `check-locale`
  OK; zrzut: wszystkie trzy miejsca pokazują ten sam stan · test właściciela: stany w trakcie gry **NOT TESTED**

- 2026-11-27 · A-04b · PR #25 · widok Gier ukrywa „Edytuj kompozycję w Studio” i „Konfiguruj scenę w Studio”,
  gdy Studio jest wyłączone (przełącznik w Ustawieniach działa bez restartu); „Mikser audio” → „Ustawienia
  dźwięku” (otwiera stronę Dźwięk zamiast Studio); `on_nav_studio_clicked` ignorowane przy ukrytym Studio;
  naprawione ucinanie podtytułu pustego stanu (wyrównanie całego layoutu psuło height-for-width) ·
  skompilowane: **tak**, testy 0 FAIL (nowy check domyślnej wartości), `check-locale` OK; zrzut: brak
  przycisków Studio · test właściciela: przełącznik „Pokaż Studio” w Ustawieniach → Aplikacja **NOT TESTED**

- 2026-11-27 · UX-08 · PR #24 · usunięte „AMD RX 9070 XT” wpisane na sztywno (badge w widoku Gier, przycisk i
  komunikat „Przywróć zalecane”); nazwa GPU z DXGI skracana przez `logic::short_gpu_name` (test), nieznany GPU
  → badge ukryty zamiast „GPU Hardware”; komunikat po „Przywróć zalecane” mówi, że trzeba kliknąć „Zastosuj” ·
  skompilowane: **tak**, testy 0 FAIL, logic ctest PASS, `check-locale` OK; zrzut: badge „Radeon RX 9070 XT”
  (wykryty na Eryk-PC) · test właściciela: nie wymaga

- 2026-11-27 · E-04 · PR #23 · `EncoderManager` wykrywa enkodery leniwie przy każdym zapytaniu (wcześniej
  tylko w jednej funkcji → „Zastosuj” zapisywało x264 na GPU AMD); wykrycie nie jest cache'owane, gdy OBS
  nie zarejestrował jeszcze enkoderów. Nowe `logic/encoder_selection` (który enkoder OBS faktycznie
  nagrywa: Simple/Advanced, „jak stream”) z testami; widok Gier i strona Nagrywanie pokazują faktyczny
  enkoder (bez zmyślonego „AMD AMF AV1”), combo kodeka startuje od bieżącego kodeka, ostrzeżenie gdy
  kodek niedostępny sprzętowo · skompilowane: **tak**, `test-playtape-core` 0 FAIL, `playtape-logic`
  ctest PASS, `check-locale` OK; zrzut: strona Nagrywanie pokazuje „AMD AMF AV1” i AV1 (profil portable) ·
  test właściciela: „Zastosuj” → klip nagrany sprzętowo **NOT TESTED**

- 2026-11-27 · przegląd · (ten PR) · przegląd PR #1–#21, pełny build PASS, `test-playtape-core` 0 FAIL,
  `check-locale` OK, uruchomienie `--portable` i zrzuty okna. Znalezione błędy (E-04 x264 przy „Zastosuj”,
  UX-08 GPU autora na sztywno, UX-09 błędne podpowiedzi skrótów, A-04b Studio nadal dostępne, AU-03,
  UX-10, L-07) → etap **M6b**; plan jakości premium → **M12**. Raport: `REVIEW_2026-11-27.md` ·
  tylko dokumentacja

- 2026-11-27 · A-04 · PR #21 · Studio domyślnie ukryte (DEC-8): `Config.studio_advanced_visible`
  (domyślnie false), przycisk nawigacji i skrót F3 nieaktywne, przełącznik „Pokaż Studio…” w
  Ustawieniach → Aplikacja; kod Studio bez zmian · skompilowane: **tak**,
  `test-playtape-core` 0 FAIL, `check-locale` exit 0 · test właściciela: **NOT TESTED**

- 2026-11-27 · T-04 · PR #20 · Linux CI (`.github/workflows/playtape-logic.yml`): build i testy
  `playtape-logic` + `scripts/check-locale.py` na `ubuntu-latest`, tylko dla zmian w logice/locale;
  AGENTS rule 10 zaktualizowana. Pełny build OBS/Windows nadal po stronie właściciela ·
  CI: **NOT TESTED** (pierwszy przebieg po pushu)

- 2026-11-27 · E-01 + DEC-2 · PR #19 · domyślny kodek **H.264** (DEC-1): zmieniona kolejność
  `best_recommended_encoder`, `get_recommended_settings`, domyślne `RecordingSettings`, etykiety i
  combo w Ustawieniach; AV1/HEVC nadal dostępne. Domyślny skrót zapisu **F8** (DEC-2) zamiast F10,
  łącznie z etykietami/locale. Decyzje DEC-3..6/8 zapisane w `BACKLOG.md` · skompilowane: **tak**,
  `test-playtape-core` 0 FAIL, `check-locale` exit 0 · test właściciela: klip H.264 na telefonie
  **NOT TESTED**

- 2026-11-27 · REL-05/06/07 · PR #18 · `docs/playtape/PRIVACY.md` (co wysyła aplikacja:
  domyślnie nic; lokalne wyjątki GSI/LoL), README linkuje Privacy/Architecture;
  `ARCHITECTURE.md` ma sekcję „Stan po M7” (wątki, config, replay, capture, audio, smart
  clips, wydania); `DEVELOPMENT.md` opisuje `playtape-logic`, `playtape-core-static`,
  testy i `release.ps1`; `SAFE_MODE_PROPOSAL.md` opisuje tryb awaryjny po 2 crashach ·
  tylko dokumentacja · test właściciela: zrzuty ekranu do README **NOT TESTED**

- 2026-11-27 · REL-03 · PR #17 · `scripts/release.ps1`: sprawdza wersję w
  `playtape-version.cmake`, buduje portable + instalator, uruchamia `verify-package.ps1`,
  zapisuje `SHA256SUMS-<wersja>.txt` i notatki z najnowszego wpisu `STATUS.md` (lub `-NotesFile`);
  `gh release create` tylko z `-Publish` (domyślnie draft) · składnia PowerShell sprawdzona
  parserem · publikacja na GitHubie: **NOT TESTED**

- 2026-11-27 · P-02 · PR #16 · w tray `m_refresh_timer` jest zatrzymywany (wcześniej tylko
  zwalniany do 3 s), a po przywróceniu okna wraca do 1 s; mikser/podgląd już były wyłączane ·
  skompilowane: **tak** · test właściciela: pomiar CPU/wybudzeń w tray **NOT TESTED**

- 2026-11-27 · AU-02 · PR #15 · ostrzeżenie o podwójnym dźwięku: przy włączonym dźwięku systemu
  strona Dźwięk pokazuje żółty komunikat (gra + system = głośniej/phasing); klucze EN/PL.
  Opcja „tylko gra + komunikator” (Discord przez `wasapi_process_output_capture`) pozostaje do
  weryfikacji · skompilowane: **tak**, `check-locale` exit 0 · test właściciela: **NOT TESTED**

- 2026-11-27 · P-01a · PR #14 · `scripts/measure-fps.ps1`: uruchamia PresentMon dla procesu gry
  przez N sekund, liczy avg FPS, 1% low, średni i p99 frametime, zapisuje surowy CSV + podsumowanie
  Markdown; brak danych = błąd, bez interpretacji. Składnia PowerShell sprawdzona parserem ·
  kompilowane: nie dotyczy · test właściciela: pomiar w CS2 **NOT TESTED**

- 2026-11-27 · D-02 · PR #13 · mniej fałszywych trafień: wykluczenia `steam.exe`,
  `steamwebhelper.exe`, `gameoverlayui.exe`, Wallpaper Engine, SteamVR, crash handlery,
  `leagueclient(.ux).exe`; `javaw.exe` liczy się jako Minecraft tylko gdy tytuł okna zaczyna się
  od „Minecraft”; Steam pomija appid 228980/250820/431960. Testy w `test_game_discovery.cpp` ·
  skompilowane: **tak**, `test-playtape-core` 0 FAIL · test właściciela: wykrywanie w praktyce
  **NOT TESTED**

- 2026-11-27 · UX-01 · PR #12 · dźwięki potwierdzenia zapisu i błędu: `Config` ma
  `sound_on_save` / `sound_on_error` / `sound_volume`; `NotificationManager` odtwarza
  `data/sounds/{saved,error}.wav` przez `QSoundEffect` (ścieżka z `obs_module_file`, tryb testowy
  bez audio). Ustawienia → Aplikacja: dwa przełączniki, suwak głośności i „Testuj dźwięk”;
  klucze EN/PL. Pliki WAV generuje `scripts/generate-sounds.py` · skompilowane: **tak**,
  `test-playtape-core` 0 FAIL, `check-locale` exit 0 · test właściciela: dźwięk w grze
  pełnoekranowej **NOT TESTED**

- 2026-11-27 · SC-04 · PR #11 · provider LoL nie startuje już z samym włączonym Smart Clips:
  `SmartClipManager` śledzi `lol_session_active_` (sesja `League of Legends.exe`), startuje
  polling tylko podczas meczu i zatrzymuje po `GameExited`/przełączeniu na inną grę; klient LoL
  nie uruchamia pollingu. Dodany test `has_lol_session()` / `is_lol_running()` ·
  skompilowane: **tak**, `test-playtape-core` 0 FAIL, `check-locale` exit 0 · test właściciela:
  w prawdziwym meczu **NOT TESTED**

- 2026-11-27 · A-01d1 · PR #10 · karta zaznaczonego źródła w Studio wyciągnięta do
  `frontend/views/selected_source_card.*`: etykiety źródła/typu/transformacji, przyciski
  dopasuj/wyśrodkuj/rozciągnij/resetuj oraz właściwości/filtry (sygnały do workspace).
  `playtape_workspace.cpp`: 3 683 → 3 583 linie · skompilowane: **tak**,
  `test-playtape-core` 0 FAIL, `check-locale` exit 0 · test właściciela: **NOT TESTED**

- 2026-11-27 · A-01c · PR #9 · cały widok Gier wyciągnięty do `frontend/views/games_view.*`:
  karta aktywnej gry, metoda/proporcje/pin, banner przechwytywania, dashboard (sprzęt, replay,
  hotkey, Smart Clips status), puste stany i tipy. Workspace przekazuje `set_session`,
  `set_capture_status`, `set_replay_state`, `set_hotkey` i odbiera sygnały akcji
  (`save/toggle replay`, Studio, Klipy, Ustawienia, ostatni klip). `playtape_workspace.cpp`:
  4 332 → 3 683 linie (od początku M7: 6 100 → 3 683) · skompilowane: **tak**,
  `test-playtape-core` 0 FAIL, `check-locale` exit 0 · test właściciela: **NOT TESTED**

- 2026-11-27 · A-01c1 · PR #8 · karta „Ostatnio Zapisana Powtórka” wyciągnięta do
  `frontend/views/recent_clip_card.*`: własne `refresh()`, miniatura/placeholder, badge,
  przyciski odtwarzania/edycji (sygnały do workspace) i otwierania folderu.
  `playtape_workspace.cpp`: 4 574 → 4 332 linie · skompilowane: **tak**,
  `test-playtape-core` 0 FAIL, `check-locale` exit 0 · test właściciela: miniatura i
  przyciski karty **NOT TESTED**

- 2026-11-27 · A-01b · PR #7 · widok Klipów wyciągnięty do `frontend/views/clips_view.*`:
  `ClipsView` opakowuje `ClipLibraryWidget` i przekazuje sygnały `edit_clip_requested` /
  `play_clip_requested`; workspace trzyma tylko wskaźnik do biblioteki · skompilowane: **tak**,
  `test-playtape-core` 0 FAIL · test właściciela: **NOT TESTED** (biblioteka/edycja/odtwarzanie
  powinny działać bez zmian)

- 2026-11-27 · A-01a3 · PR #6 · ostatnia strona Ustawień wyciągnięta: `recording_page.*`
  (ekran/rozdzielczość/FPS/kodek/rate control/CBR, długość bufora z debounce, parametry
  zaawansowane, auto-replay/auto-save, „Zastosuj” z R-06, karta folderu nagrań). Workspace
  deleguje `refresh_display_settings()` i sygnały `notification_requested`,
  `replay_duration_changed`, `auto_replay_changed`. **A-01a kompletne**:
  `playtape_workspace.cpp` 6 100 → 4 574 linii · skompilowane: **tak**, `test-playtape-core`
  0 FAIL, `check-locale` exit 0 · test właściciela: wygląd i działanie **NOT TESTED**
  (`MANUAL_TEST_CHECKLIST.md`)

- 2026-11-27 · A-01a2 · PR #5 · wyciągnięte kolejne strony Ustawień: `application_page.*`
  (interfejs, autostart, zasobnik, powiadomienia, „O programie”), `hotkeys_page.*` (wszystkie
  globalne skróty + reset), `smart_clips_page.*` (przełączniki, timing, instalacja CS2 GSI,
  status telemetrii). Workspace przekazuje tylko sygnały (`notification_requested`,
  `ui_mode_changed`, `hotkeys_changed`, `status_changed`). `playtape_workspace.cpp` z ~6 100
  do ~5 300 linii · skompilowane: **tak**, `test-playtape-core` 0 FAIL, `check-locale` exit 0 ·
  test właściciela: wygląd i działanie stron **NOT TESTED** (`MANUAL_TEST_CHECKLIST.md`)

- 2026-11-27 · A-01a1 · PR #4 · wyciągnięte dwie strony Ustawień z `playtape_workspace.cpp`:
  `frontend/views/settings/diagnostics_page.*` (aktualizacje + 5 domen diagnostyki) i
  `audio_page.*` (mikrofon, tryb hotkeya, ścieżki, preset głosu, dźwięk systemu) + wspólny
  `frontend/tr_text.hpp`; workspace tylko tworzy strony i przekazuje `mixer_changed` /
  `notification_requested`. `playtape_workspace.cpp`: −430 linii · skompilowane: **tak**,
  `test-playtape-core` 0 FAIL, `check-locale` exit 0 · test właściciela: wygląd i działanie
  obu stron **NOT TESTED** (`MANUAL_TEST_CHECKLIST.md`)

- 2026-11-27 · T-02b, T-03, C-03, AU-01, R-06, C-04 · PR #3 · T-02b: do `playtape-logic` przeniesiono
  `calculate_*` i rozdzielczości, aspect-fit, `GameIdentity`/`GameSessionInfo`, silnik highlightów
  (JSON został w pluginie); T-03: plugin i testy linkują jedną `playtape-core-static`; C-03: źródła
  PlayTape dostają flagę `playtape_managed`, cudze źródła przechwytywania są tylko logowane, a `tick()`
  patrzy na scenę profilu; AU-01: kanały audio 10/11/12 + migracja starych źródeł z kanałów 1–3
  (urządzenia OBS zostawione bez zmian); R-06: `ReplayController::restart_with()` czeka na
  `REPLAY_BUFFER_STOPPED`, robi `ResetVideo`/`ResetOutputs` i wznawia bufor z tym samym ownership;
  C-04: sygnały `hooked`/`unhooked` + timer 1 Hz tylko przy aktywnej grze, UI nie steruje już stanem
  przechwytywania · skompilowane: **tak** (pełny build), `test-playtape-core` 0 FAIL,
  `playtape-logic` ctest PASS na Windows · test właściciela: **NOT TESTED** dla AU-01/R-06/C-04
  (`MANUAL_TEST_CHECKLIST.md`); Linux **NOT TESTED**

- 2026-11-27 · R-05, C-01, C-02, SC-01, SC-02, L-05, R-07 · PR #2 · R-05: `ensure_replay_buffer_output`
  tylko włącza RecRB, normalizacja starych profili raz (`migrated_obs_defaults_v1`); C-01: fallback na
  WGC po 8 s bez klatek także przy aktywnym buforze (nie w trakcie zapisu), zapis w profilu bez
  `manual_override`, powiadomienie; C-02: kodowanie `#`/`:` w ciągu okna; SC-01: losowy token GSI
  zapisywany w configu i pliku `.cfg` (wcześniej provider i plik miały różne tokeny → wszystkie zdarzenia
  odrzucane); SC-02: składanie żądań HTTP z kawałków, limit 1 MB, timeout 5 s; L-05: manifest UTF-8 +
  `path_utils.hpp` (reszta miejsc: L-05b); R-07: auto-zapis klipu przy wyjściu z gry · skompilowane:
  **tak**, testy 0 FAIL · test właściciela w grze: **NOT TESTED** (`MANUAL_TEST_CHECKLIST.md`)

- 2026-11-27 · T-01/T-05/U-01/R-01..R-03 weryfikacja · PR #2 · build + testy na Windows (Eryk-PC).
  Błąd kompilacji R-01 (brak `util/config-file.h`). PT_CHECK ujawnił realne błędy, naprawione:
  odroczony stop podczas zapisu nigdy się nie wykonywał; dwie gry z tym samym `game.exe` dzieliły
  profil; głośność gry z profilu ignorowana bez źródła OBS; seek w edytorze lądował na poprzedniej
  klatce kluczowej; klipy po wyjściu z gry trafiały do „Inne nagrania”; manifest aktualizacji nie
  czytał zagnieżdżonych paczek (url/size_bytes); aktualizacja nie była blokowana przy zewnętrznym
  buforze; odrzucony zapis smart clipu oznaczał następny ręczny klip. Plus nieaktualne oczekiwania
  testów i współdzielony stan singletonów między pakietami · skompilowane: **tak**, testy 0 FAIL ·
  test właściciela w grze: **NOT TESTED** (lista w `MANUAL_TEST_CHECKLIST.md`)

- 2026-11-27 · audyt · (ten PR) · audyt kodu/UX, `AUDIT_2026-11-27.md`, `BACKLOG.md`,
  `MANUAL_TEST_CHECKLIST.md`, nowa `ROADMAP.md`, zasady pracy autonomicznej w `AGENTS.md` ·
  tylko dokumentacja, kodu nie zmieniano · nie dotyczy

## Historia wersji

| Wersja | Data | Etap | Raport |
|---|---|---|---|
| 0.20.0-alpha.1 | 2026-11-29 | REL-09..13: kandydat alfy, instalator i archiwum źródeł zweryfikowane statycznie; publikacja NO-GO do fizycznego odbioru Windows, podpisu i domknięcia źródeł zależności | [ALPHA_RELEASE_MATERIALS.md](ALPHA_RELEASE_MATERIALS.md) |
| 0.19.0 | 2026-11-28 | REL-08: lokalne paczki portable i instalator, weryfikacja PASS | [PR #83](https://github.com/9Erza/PlayTape/pull/83) |
| 0.18.2 | 2026-11-14 | M5-F: profile przechwytywania per gra, 4:3 stretched, responsywny UI Gier | `M5F_CAPTURE_AND_LAYOUT_FIXES.md` |
| 0.18.1 | 2026-11-14 | M5-E: start bez safe mode, auto-fit Studio, domyślne ustawienia ekranu | `M5E_CRITICAL_RUNTIME_FIXES.md` |
| 0.18.0 | 2026-11-14 | M5-D: głęboki audyt kodu | `M5D_DEEP_CODE_AUDIT.md` |
| 0.17.x | 2026-11-14 | M5-A–C: domknięcie produktu, stabilność, Windows shell, multi-monitor | `M5A_*`, `M5B_*`, `M5C_*` |
| 0.15–0.16 | 2026-11-13/14 | M4-E–F: silnik nagrywania, profile kodowania, redesign UI | `M4E_*`, `M4F*_*` |
| 0.10–0.14 | 2026-11-13 | M3-F–M4-D: instalator, diagnostyka, aktualizacje, smart clips | `M3F_*`, `M4A_*`–`M4D_*` |
| < 0.10 | 2026-11-11/12 | M0–M3-E: fundament, wykrywanie gier, replay, workspace, audio, klipy, tray | `M1A_*`–`M3E_*` |

(Daty i wersje odtworzone z historii gita i nazw paczek w `dist/`.)
