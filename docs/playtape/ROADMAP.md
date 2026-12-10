# PlayTape — Roadmapa

> Aktualizacja: 2026-12-10 (audyt i plan 2026-12). Pierwotnie po audycie [`AUDIT_2026-11-27.md`](AUDIT_2026-11-27.md).
> Szczegóły każdego zadania (pliki, kroki, kryteria akceptacji): [`BACKLOG.md`](BACKLOG.md).
>
> **Cel produktu:** lekka alternatywa dla ShadowPlay/Medal na Windows 11 — replay buffer
> startujący sam z grą, zapis klipu jednym skrótem, biblioteka i szybkie przycinanie/udostępnianie,
> bez kont, chmury i telemetrii, z zerowym narzutem w idle. Darmowy rdzeń, ewentualne Premium
> później jako usługi (patrz M11).

## Plan 2026-12 (priorytet, agenci: kod, funkcje, wydajność)

Z audytu [`AUDIT_2026-12-10.md`](AUDIT_2026-12-10.md); karty w `BACKLOG.md` → „Karty z audytu 2026-12-10”.
UI tylko przy okazji. **Właściciel może grać na tym PC:** bez okien aplikacji, bez `-Tour`, bez zabijania jego
PlayTape (patrz AGENTS.md). Zadania „tylko Windows” wymagają buildu MSVC; reszta da się zrobić i sprawdzić na Linuksie.

| # | Stan | ID | Zadanie | Prio | Rozm. | Gdzie | Zależy od |
|---|---|---|---|---|---|---|---|
| 1 | ✅ | GIT-01 | Scalić wydanie 0.20.0-alpha.1 (#151) do `main`, zamknąć #142–#150 (bez tagu/Release), [PR #151](https://github.com/9Erza/PlayTape/pull/151) | P0 | S | Windows | — |
| 2 | 🔧 | DEV-03 | `agent-check.ps1`: nie zabija PlayTape właściciela, niski priorytet, `-Jobs`, `-Tour` tylko z `-AllowWindows` ([PR #153](https://github.com/9Erza/PlayTape/pull/153), czeka na build Windows) | P0 | S | Windows | — |
| 3 | 🔧 | L-12 | Pozostałe ścieżki UTF-8 bez `to_path` (zapis klipu, Steam VDF, Epic) ([PR #153](https://github.com/9Erza/PlayTape/pull/153), czeka na build Windows) | P1 | S | Windows | — |
| 4 | ✅ | T-08 | CI: `-Werror` + ASan/UBSan dla logiki | P1 | S | Linux | — |
| 5 | ⬜ | PERF-03 | Zapis klipu bez `ffprobe`/Kosza na wątku UI | P1 | M | Windows | GIT-01 |
| 6 | ⬜ | T-09 | Parsery GSI/ffprobe/Releases w `playtape-logic` + testy brzegowe | P1 | M | Linux | T-08 |
| 7 | ⬜ | DEV-04 | Tour `offscreen` bez okien na pulpicie | P1 | M | Windows | DEV-03 |
| 8 | ⬜ | A-02b | Potok „po zapisie klipu” z workspace do `core/` | P2 | M | Windows | PERF-03 |
| 9 | ⬜ | PERF-04 | Tryb oszczędny także przy minimalizacji | P2 | S | Windows | — |
| 10 | ⬜ | DOC-01 | Lżejsze STATUS/ROADMAP/ARCHITECTURE dla agentów | P2 | S | Linux | GIT-01 |
| 11 | ⬜ | R-08 | Ostrzeżenie o miejscu na dysku przed startem bufora (funkcja) | P3 | S | Linux+Windows | — |
| 12 | ⬜ | SC-08 | Smart Clips dla Dota 2 przez GSI (funkcja) | P3 | M | Linux+Windows | T-09 |
| 13 | ⬜ | BUILD-01 | Świeży build przechodzi na MSVC 19.52 bez ręcznej flagi | P1 | S | Windows | — |

🔧 = kod gotowy w PR, nieskompilowany: agent z Windows uruchamia `agent-check.ps1`, przy GREEN scala i zmienia na ✅/🧪.

Bez zmian czekają na właściciela: M6-T, P-01 (FPS), REL-01 (repo publiczne), REL-02 (podpis), B-01 (DEC-3).

## Przebudowa produktu (priorytet)

[Plan przebudowy PlayTape](PREMIUM_REDESIGN.md) opisuje przepływy, reguły układu i kryteria odbioru.
Najpierw dopracuj działanie aplikacji w Windows i podstawowy przepływ klipów. Nowe funkcje mają własne kryteria odbioru.

| ID | Zadanie | Zależy od | Stan |
|---|---|---|---|
| WIN-01 | Pasek okna i obszar roboczy Windows | — | ✅ [PR #96](https://github.com/9Erza/PlayTape/pull/96) |
| UX-25 | Stopka i bezpośrednie linki repozytorium i wsparcia | WIN-01 | ✅ [PR #97](https://github.com/9Erza/PlayTape/pull/97) |
| UX-19 | Główna nawigacja i ekran Przechwytywanie | — | 🧪 [PR #92](https://github.com/9Erza/PlayTape/pull/92) |
| UX-20 | Edytor z dużym podglądem, panelem zakresu i eksportu | UX-19 | ✅ [PR #93](https://github.com/9Erza/PlayTape/pull/93) |
| UX-20b | Pusty edytor z powrotem do biblioteki | UX-20 | ✅ [PR #95](https://github.com/9Erza/PlayTape/pull/95) |
| UX-21 | Biblioteka do szybkiego przeglądania i organizowania klipów | UX-19 | ✅ [PR #94](https://github.com/9Erza/PlayTape/pull/94) |
| UX-22a | Ustawienia nagrywania i aplikacji | WIN-01, UX-19 | 🧪 [PR #98](https://github.com/9Erza/PlayTape/pull/98) |
| UX-22b | Dźwięk, skróty i kreator | UX-22a | 🧪 [PR #99](https://github.com/9Erza/PlayTape/pull/99) |
| UX-22c | Studio, w tym ST-01 i ST-02 | UX-22a | 🧪 [PR #100](https://github.com/9Erza/PlayTape/pull/100) |
| QA-01 | Okno, DPI, klawiatura i macierz monitorów | WIN-01, UX-25, UX-22a | 🧪 [PR #103](https://github.com/9Erza/PlayTape/pull/103) |
| UX-26 | Odzyskiwanie po błędach zapisu i eksportu | UX-20, UX-22a | 🧪 [PR #101](https://github.com/9Erza/PlayTape/pull/101) |
| UX-27 | Zarządzanie zaznaczeniem klipów w bibliotece | UX-21 | 🧪 [PR #102](https://github.com/9Erza/PlayTape/pull/102) |
| STUDIO-01 | Studio zawsze widoczne: sceny, kamera i nakładki | UX-22c | 🧪 [PR #105](https://github.com/9Erza/PlayTape/pull/105) |
| UX-23 | Pełna ścieżka od gry do klipu i testy wydajności | UX-22a–c, QA-01 | ⬜ |
| UX-24a | Aktualne zrzuty i README po przebudowie UI | QA-01 | 🧪 [PR #104](https://github.com/9Erza/PlayTape/pull/104) |
| UX-24 | Paczki i podstrona po odbiorze UI | UX-23, UX-24a | ⬜ |

## Po przebudowie

| Kolejność | ID | Następny wynik |
|---|---|---|
| P1 | WIN-02 | Ujednolicony start okna i podgląd sesyjny; decyzja startu jest testowalna, wejście do PlayTape wyłącza podgląd Classic. Odbiór okna i zasobnika pozostaje otwarty. |
| 1 | UX-15 | 🧪 Skalowanie Qt i nawigacja klawiaturą w [PR #106](https://github.com/9Erza/PlayTape/pull/106). Macierz fizyczna w QA-01. |
| 2 | UX-03 | 🧪 „Zastosuj / Cofnij” w Nagrywaniu, ze szkicem zachowanym między kartami ([PR #107](https://github.com/9Erza/PlayTape/pull/107)). Do sprawdzenia zmiana przy aktywnym buforze. |
| 3 | UX-14b | 🧪 Własne okna scen w Studio, odrębny tryb Classic w ustawieniach ([PR #108](https://github.com/9Erza/PlayTape/pull/108)). |
| 4 | UX-14c | 🧪 Komunikaty przy nieudanym dodawaniu kamery lub nakładki URL ([PR #109](https://github.com/9Erza/PlayTape/pull/109)). |
| 5 | UX-14d | 🧪 Komunikaty PlayTape dla błędów nagrywania i bufora z akcją naprawczą ([PR #110](https://github.com/9Erza/PlayTape/pull/110)). |
| 6 | UX-14e | 🧪 Właściwości i filtry źródeł stosują wygląd PlayTape oraz zachowują możliwości wtyczek ([PR #111](https://github.com/9Erza/PlayTape/pull/111)). |
| 7 | STUDIO-02 | 🧪 Czytelne przyciski nowej sceny i opcji sceny, test klawiatury i zrzuty przy 1280×720 oraz 125% Qt ([PR #113](https://github.com/9Erza/PlayTape/pull/113)). |
| 8 | STUDIO-03 | 🧪 Typ źródła, widoczność i blokada są czytelne w PL i EN przy 1280×720 i 125% Qt ([PR #114](https://github.com/9Erza/PlayTape/pull/114)). |
| 9 | STUDIO-04 | ✅ Czytelne szybkie akcje i przycisk podglądu w pustym Studio; poprawki po opinii (podgląd tylko w Studio, motyw Właściwości/Filtry, odtwarzacz) ([PR #115](https://github.com/9Erza/PlayTape/pull/115)). `agent-check.ps1 -Tour` GREEN, 52 PNG. |
| 10 | WIN-03a | 🧪 Własne okno odzyskiwania PlayTape zamiast fallbacku OBS ([PR #125](https://github.com/9Erza/PlayTape/pull/125)); ścieżka startu **NOT TESTED** | P1 | S | WIN-02 |
| 11 | WIN-03b | 🧪 Classic OBS tylko w buildzie dev: bez przycisku, hotkeya i wyboru trybu w produkcji ([PR #126](https://github.com/9Erza/PlayTape/pull/126)); start **NOT TESTED** | P1 | S | WIN-03a |
| 12 | WIN-03c | 🧪 PlayTape-owned host window: workspace w PlayTapeMainWindow, OBSBasic ukryty jako silnik ([PR #127](https://github.com/9Erza/PlayTape/pull/127)); start/tray/close **NOT TESTED** | P1 | M | WIN-03b |
| 13 | BRAND-02 | ✅ Komunikat awarii mówi PlayTape, nie OBS ([PR #128](https://github.com/9Erza/PlayTape/pull/128)); okno awarii **NOT TESTED** | P2 | S | BRAND-01 |
| 14 | WIN-03d | 🧪 Awaria wtyczki: PlayTape message i exit, bez okna OBS ([PR #129](https://github.com/9Erza/PlayTape/pull/129)); **NOT TESTED** | P1 | S | WIN-03c |
| 15 | WIN-04 | 🧪 Właściwości źródła w oknie PlayTape zamiast `OBSBasicProperties` ([PR #130](https://github.com/9Erza/PlayTape/pull/130)); dialog **NOT TESTED** | P1 | M | WIN-03c |
| 16 | WIN-05 | 🧪 Filtry źródła w oknie PlayTape zamiast `OBSBasicFilters` ([PR #131](https://github.com/9Erza/PlayTape/pull/131)); dialog **NOT TESTED** | P1 | M | WIN-04 |
| 17 | WIN-06 | 🧪 Własny pasek tytułu: PlayTape header z przyciskami okna, natywny Snap/resize/Alt+Spacja ([PR #134](https://github.com/9Erza/PlayTape/pull/134)); wygląd i Snap **NOT TESTED** | P1 | L | WIN-03c |
| 18 | WIN-07 | 🧪 Przeciąganie nagłówka, obrys przywróconego okna i krawędzie zależne od DPI ([PR #138](https://github.com/9Erza/PlayTape/pull/138)) | P1 | S | WIN-06 |
| 19 | WIN-08 | 🧪 Sprawdzenie docelowego odbiorcy kliknięć Windows, spokojniejszy obrys i prostszy pusty stan Klipów | P1 | S | WIN-07 |
| 18 | PERF-02 | 🧪 D3D11VA dla 4K AV1: seek 640-735 ms vs 850-1030, pamięć +247 vs +628 MB ([PR #135](https://github.com/9Erza/PlayTape/pull/135)); GPU/app **NOT TESTED** | P1 | M | PERF-01b |
| 👤 | UX-23 | Nagrywanie i pomiary w prawdziwym środowisku. Pozostałe prace mogą iść niezależnie. |
|  | UX-24 | Paczki i strona po UX-23. |

- **PLAY-01 (P1)** — synchronizacja odtwarzacza. Test syntetycznych klipów przeszedł, w tym opóźnione audio, kolejne seeki i ponowne otwarcie. Odbiór aplikacji i fizycznego audio pozostaje otwarty.

## Next up (kolejność dla agenta, 2026-11-28)

Po odblokowanych zadaniach z sekcji „Przebudowa produktu” i „Po przebudowie” wróć do tej listy. Każde zadanie: osobna gałąź i PR, `scripts\agent-check.ps1 -Tour` = GREEN przed merge,
karta w `BACKLOG.md` = definicja ukończenia. Pomijaj 👤 i ❓.

| # | ID | Zadanie (krótko) | Rozmiar | Gotowe, gdy |
|---|---|---|---|---|
| 1 | ~~N-01~~ ✅ PR #78 | Nieudany zapis powtórki → dźwięk błędu + toast/tray (`notify_replay_error` z `ReplayController`) | S | test: odrzucony/timeout zapis w trybie testowym wywołuje powiadomienie (licznik/typ), klucze EN/PL |
| 2 | ~~N-02~~ ✅ PR #79 | Utrata przechwytywania → `notify_capture_lost` (debounce 60 s) | S | test w `test_capture_state.cpp`; brak powiadomień przy normalnym wyjściu z gry |
| 3 | ~~DEV-01~~ ✅ PR #80 | „Doktor kompozycji” tylko w buildzie `PLAYTAPE_DEV_TOOLS` (skrót i menu znikają w zwykłym) | S | zwykły build bez `composition_doctor.cpp`; dev build kompiluje się |
| 4 | ~~SC-07~~ ✅ PR #81 | Wyłączenie Smart Clips CS2 usuwa `gamestate_integration_playtape.cfg`; instalator usuwa przy deinstalacji | S | test z katalogiem tymczasowym; wpis w `.iss` |
| 5 | ~~UX-15a~~ ✅ [PR #82](https://github.com/9Erza/PlayTape/pull/82) | Strona Skróty przy 1280×720: cała prawa kolumna i przycisk „Przywróć” | S | zrzuty 1280 i 1920 bez poziomych przycięć |
| 6 | ~~REL-08~~ ✅ [PR #83](https://github.com/9Erza/PlayTape/pull/83) | Wersja `0.19.0`, portable i instalator, `verify-package.ps1` PASS | S | paczki w `dist/0.19.0/`, wpis w `STATUS.md` |
| 6a | ~~UX-17~~ ✅ [PR #84](https://github.com/9Erza/PlayTape/pull/84) | Ekran Gry i stopka z linkami projektu (priorytet właściciela) | M | zrzuty Gry i menu, test adresów |
| 7 | ~~L-09~~ ✅ [PR #85](https://github.com/9Erza/PlayTape/pull/85) | Osiem klatek na miniaturze klipu, gotowych przed najechaniem | M | zrzut w tourze, najechanie i przewijanie nie uruchamiają dekodowania |
| 8 | ~~A-01d2~~ ✅ [PR #86](https://github.com/9Erza/PlayTape/pull/86) | Oddzielny widok Studio i zrzuty w tourze | M | identyczne zrzuty w obu rozmiarach |
| 8a | ~~A-01d3~~ ✅ [PR #87](https://github.com/9Erza/PlayTape/pull/87) | Akcje źródeł w Studio | M | workspace 2 984 linie, identyczne zrzuty |
| 9 | ~~A-01e~~ ✅ [PR #88](https://github.com/9Erza/PlayTape/pull/88) | Wspólny QSS i paleta, migracja Studio i karty ostatniego klipu | M | bez inline QSS w tych plikach, identyczne zrzuty |
| 10 | ~~D-01b2~~ 🧪 [PR #89](https://github.com/9Erza/PlayTape/pull/89) | EA app / Battle.net / Xbox (MSIX) w katalogu | M | testy parserów i log; sprawdzenie gier na żywo pozostaje na liście ręcznej |
| 11 | ~~UX-18~~ ✅ [PR #90](https://github.com/9Erza/PlayTape/pull/90) | Wspólny styl biblioteki, edytora i ustawień | M | zrzuty PL i EN, akcje edytora dostępne przez Tab |
| 12 | ~~BRAND-01~~ ✅ [PR #91](https://github.com/9Erza/PlayTape/pull/91) | Oficjalna ikona i README | S | nagłówek, ikona Windows, obrazy README |
| 13 | ~~WEB-01~~ ✅ | Lokalna karta PlayTape dla erza.studio | M | `codex/playtape-project-page`, EN/PL na desktopie i telefonie |

Czeka na właściciela (nie rób): M6-T (test 0.18.x/0.19 w grze wg `MANUAL_TEST_CHECKLIST.md`), P-01 (FPS w CS2),
REL-01 (decyzja: repo publiczne), REL-02 (certyfikat), B-01 (DEC-3), C-06 (wymaga testu anti-cheat po PR).

## Jak agent wybiera zadanie

1. Weź **pierwsze nieodhaczone** zadanie z **najniższego** etapu, którego zależności są zrobione
   (kolumna „Zależy od”) i które nie jest oznaczone `👤` (tylko właściciel) ani `❓` (czeka na decyzję).
2. Jeśli właściciel wskazał inne zadanie — rób to wskazane.
3. Jedno zadanie = jedna gałąź = jeden PR do `main`. Duże zadania (`L`) dziel na podzadania
   (np. A-01a, A-01b) i rób po kolei.
4. Po zakończeniu: zamień `⬜` na `✅` i dopisz link do PR; jeśli zostaje test właściciela —
   użyj `🧪` („czeka na test właściciela”). Dopisz wpis w `STATUS.md`.
5. Znalazłeś nowy błąd? Dopisz kartę na końcu odpowiedniego etapu w `BACKLOG.md` (nowe ID) i
   wiersz tutaj. Nie naprawiaj „przy okazji” w niezwiązanym PR.

Legenda: ⬜ do zrobienia · ✅ zrobione · 🧪 zrobione, czeka na test właściciela ·
👤 tylko właściciel · ❓ czeka na decyzję (patrz „Decyzje” w `BACKLOG.md`) ·
Rozmiar: S / M / L.

> **2026-11-29:** właściciel zaakceptował wszystkie otwarte pozycje, w tym 🧪, bez dodatkowych testów.
> Pozostają technicznie nieprzetestowane (gra, FPS, anti-cheat, DPI/Snap, podpis), ale są zamknięte decyzją właściciela.

## M6 — Zaufanie i krytyczne błędy (teraz)

Cel: testy, którym można wierzyć, rdzeń (bufor, zapis, przechwytywanie) działa zgodnie z
ustawieniami, aplikacja nie łączy się z siecią bez wiedzy użytkownika.

| Stan | ID | Zadanie | Prio | Rozm. | Zależy od |
|---|---|---|---|---|---|
| ✅ | — | Fork na GitHubie, `AGENTS.md`, `STATUS.md`, roadmapa, audyt | — | — | — |
| ✅ | T-01 | `PT_CHECK` zamiast `assert` — testy naprawdę testują (PR #2; zbudowane, 0 FAIL na Windows 2026-11-27) | P0 | S | — |
| ✅ | T-05 | `scripts/check-locale.py` + brakujące 21 kluczy (PR #2) | P1 | S | — |
| 🧪 | U-01 | Wyłączyć auto-aktualizator OBS i „What's New” (PR #2, zbudowane; czeka na test „Cisza sieciowa”) | P0 | S | — |
| 🧪 | R-01 | Długość bufora naprawdę stosowana (globalnie i per gra) (PR #2, zbudowane, testy PASS; czeka na test w grze) | P0 | M | — |
| 🧪 | R-02 | Watchdog zapisu (koniec zawieszeń w `Saving`) (PR #2, zbudowane, testy PASS; czeka na test w grze) | P1 | S | — |
| 🧪 | R-03 | Zatrzymanie bufora po wyjściu z gry przy `Saving`/`Starting` (PR #2, zbudowane, testy PASS; test tylko dla `Saving`; czeka na test w grze) | P1 | S | R-02 |
| 🧪 | R-05 | `ensure_replay_buffer_output` nie nadpisuje ustawień użytkownika (PR #2, zbudowane, testy PASS) | P1 | S | — |
| 🧪 | C-01 | Fallback Game→Window Capture działa przy aktywnym buforze (PR #2, zbudowane, testy PASS) | P1 | S | — |
| ✅ | C-02 | Escape ciągu okna `title:class:exe` (PR #2, zbudowane, testy PASS) | P1 | S | — |
| 🧪 | SC-01 | Token CS2 GSI generowany i spójny (PR #2, zbudowane, testy PASS) | P1 | S | — |
| ✅ | SC-02 | Buforowanie żądań HTTP w GSI (PR #2, zbudowane, testy PASS) | P1 | S | — |
| 🧪 | L-05 | Ścieżki Unicode (manifest UTF-8 + helper ścieżek) (PR #2: manifest, `path_utils.hpp`, ClipIndex/CrashRecovery/Diagnostics/RecordingDiagnostics; zbudowane, testy PASS) | P1 | S+M | — |
| ✅ | L-05b | Pozostałe miejsca `path(std::string)` / `.string()` (update_manager, diagnostic_bundle, game_catalog, autostart, workspace) → `to_path`/`to_utf8` | P2 | S | L-05 |
| 🧪 | R-07 | Zaimplementować „auto-zapis po zakończeniu gry” (PR #2, zbudowane, testy PASS) | P2 | S | R-03 |
| ⬜ 👤 | M6-T | Świeży build z czystego klonu + test ręczny 0.18.x wg `MANUAL_TEST_CHECKLIST.md` | — | — | U-01, R-01 |

## M6b — Błędy z przeglądu 2026-11-27 (pierwszeństwo)

Źródło: [`REVIEW_2026-11-27.md`](archive/REVIEW_2026-11-27.md) — przegląd PR #1–#21 i uruchomienie aplikacji.

| Stan | ID | Zadanie | Prio | Rozm. | Zależy od |
|---|---|---|---|---|---|
| 🧪 | E-04 | Wykrywanie enkoderów przed UI i „Zastosuj” (PR #23; zbudowane, testy PASS; etykiety pokazują faktyczny enkoder OBS) | P0 | S | — |
| 🧪 | R-09 | Strona Nagrywanie startuje z bieżących ustawień OBS (rozdzielczość, FPS, rate control, długość bufora) (PR #27; zbudowane, testy PASS, zrzut OK) | P0 | S | E-04 |
| ✅ | UX-08 | Usunąć zahardkodowany GPU „AMD RX 9070 XT” z UI (PR #24; nazwa z DXGI, brak → ukryty badge) | P0 | S | E-04 |
| ✅ | UX-09 | Prawdziwe skróty i jeden spójny stan bufora w UI (PR #26; zbudowane, testy PASS, zrzut OK) | P1 | S | — |
| 🧪 | A-04b | Studio naprawdę ukryte (przyciski w widoku Gier) (PR #25; zbudowane, testy PASS, zrzut OK) | P1 | S | A-04 |
| 🧪 | AU-03 | Migracja kanałów audio przy każdym starcie (PR #29: zapis kolekcji po migracji, źródła audio PlayTape prywatne; log z 2 startów OK) | P1 | S | AU-01 |
| ✅ | UX-10 | Motyw naprawdę działa (przyciski i karty), kompaktowy banner awarii (PR #28; zrzuty przed/po w `screenshots/`) | P1 | S | — |
| ✅ | L-07 | Klipy: miniatury z 40% klipu (kolejka ≤2 ffmpeg), bez zmyślonych metadanych, ffmpeg bez ścieżki dewelopera (PR #30). Kategoria gry starych klipów: niemożliwa do odtworzenia (nowe klipy dostają grę przy zapisie) | P2 | M | — |

## M7 — Architektura pod autonomiczny rozwój

Cel: jeden model wątków, logika kompilowalna na Linuksie (agenci w chmurze mogą testować),
mniejsze pliki, mniej ryzyka przy każdej zmianie.

| Stan | ID | Zadanie | Prio | Rozm. | Zależy od |
|---|---|---|---|---|---|
| 🧪 | R-04 | Serwisy rdzenia tylko na wątku głównym (`post_to_main`) (zbudowane, testy PASS) | P1 | M | T-01 |
| ✅ | A-02 | Bezpieczny `Config` (mutex, debounce zapisu) (zbudowane, testy PASS; 22 ustawienia w UI przez `update()`) | P1 | S | R-04 |
| 🧪 | T-02a | Biblioteka `playtape-logic` (VDF/ACF/Epic, semver, ciąg okna) + testy, samodzielny CMake/ctest (zbudowane i przetestowane samodzielnie MSVC; **Linux NOT TESTED**) | P1 | M | T-01 |
| ✅ | T-02b | Przenieść resztę do `logic/`: `calculate_*` z `recording_profile`, matematyka aspect-fit, maszyna stanów sesji, `highlight_rules` (bez `QJsonObject`) (PR #3; zbudowane, testy PASS) | P1 | M | T-02a |
| ✅ | T-03 | Wspólna biblioteka statyczna dla pluginu i testów (`playtape-core-static`) (PR #3) | P2 | M | T-02 |
| ✅ | T-04 | CI: Linux (logika + lokalizacja) (PR #20; workflow `playtape-logic.yml`) | P2 | M | T-02, DEC-4 |
| ✅ | U-03 | Kod demo/capture suite za opcją `PLAYTAPE_DEV_TOOLS` (zbudowane; DLL bez flag demo) | P2 | S | — |
| ✅ | E-03 | Jedno źródło wersji + `scripts/bump-version.ps1` (zbudowane; PlayTape.exe 0.18.2-m5f z `playtape-version.cmake`) | P2 | S | — |
| ✅ | C-03 | Zarządzanie wyłącznie własnymi źródłami przechwytywania (PR #3; test logiki planu źródeł) | P1 | M | R-04 |
| 🧪 | AU-01 | Kanały audio poza zakresem OBS (PR #3: kanały 10–12 + migracja; czeka na test właściciela) | P1 | M | R-04 |
| 🧪 | R-06 | Poprawne stosowanie ustawień nagrywania (bez wyścigu, z `ResetVideo`) (PR #3; test case 25; czeka na test właściciela) | P2 | M | R-04, R-05 |
| 🧪 | C-04 | Stan przechwytywania zdarzeniowo (sygnały `hooked/unhooked`, timer 1 Hz tylko w grze) (PR #3; czeka na test właściciela) | P2 | M | R-04, C-03 |
| ✅ | A-01a1 | Podział workspace: wyciągnięte strony „Dźwięk” i „Aktualizacje i diagnostyka” do `frontend/views/settings/` (PR #4; zbudowane, testy PASS, wygląd do sprawdzenia) | P1 | M | T-01 |
| ✅ | A-01a2 | Podział workspace: strony „Aplikacja”, „Skróty klawiszowe” i „Smart Clips” (PR #5; zbudowane, testy PASS, wygląd do sprawdzenia) | P1 | M | A-01a1 |
| ✅ | A-01a3 | Podział workspace: strona „Nagrywanie” + karta folderu nagrań (PR #6; zbudowane, testy PASS, wygląd do sprawdzenia) | P1 | M | A-01a2 |
| ✅ | A-01a | Podział workspace: wszystkie strony Ustawień w `frontend/views/settings/` (PR #4–#6); `playtape_workspace.cpp` 6 100 → 4 332 linii po A-01c1 | P1 | M | T-01 |
| ✅ | A-01b | Podział workspace: widok Klipów (`frontend/views/clips_view.*`) (PR #7; zbudowane, testy PASS) | P1 | M | A-01a |
| ✅ | A-01c1 | Podział workspace: karta „Ostatnio Zapisana Powtórka” → `frontend/views/recent_clip_card.*` (PR #8; zbudowane, testy PASS) | P1 | M | A-01b |
| ✅ | A-01c | Podział workspace: widok Gier (`frontend/views/games_view.*`: karta gry, dashboard, puste stany) (PR #9; zbudowane, testy PASS) | P1 | M | A-01c1 |
| ✅ | A-01d1 | Podział workspace: karta zaznaczonego źródła → `frontend/views/selected_source_card.*` (PR #10; zbudowane, testy PASS) | P1 | M | A-01c |
| ✅ | A-01d2 | Podział workspace: widok Studio (płótno, lista źródeł, pasek profilu, [PR #86](https://github.com/9Erza/PlayTape/pull/86)) | P1 | M | A-01d1 |
| ✅ | A-01d3 | Podział workspace: akcje źródeł i ich przekształcenia ([PR #87](https://github.com/9Erza/PlayTape/pull/87)) | P1 | M | A-01d2 |
| ✅ | A-01e | Motyw z tokenów i selektory Studio oraz ostatniego klipu ([PR #88](https://github.com/9Erza/PlayTape/pull/88)) | P2 | M | A-01d3 |
| 🧪 | ST-01 | Szybkie dodawanie tekstu i porównanie nazw źródeł ([PR #100](https://github.com/9Erza/PlayTape/pull/100)) | P2 | S | A-01d3 |
| 🧪 | ST-02 | Studio przy 1280×720: etykiety przekształceń i miksera ([PR #100](https://github.com/9Erza/PlayTape/pull/100)) | P2 | S | A-01d3 |

## M8 — Pętla „graj → zapisz → udostępnij” (UX)

Cel: doświadczenie na poziomie ShadowPlay/Medal: działa od pierwszego uruchomienia, słychać
potwierdzenie, klip łatwo wysłać znajomym, interfejs po polsku i angielsku.

| Stan | ID | Zadanie | Prio | Rozm. | Zależy od |
|---|---|---|---|---|---|
| 🧪 | UX-01 | Dźwięk potwierdzenia zapisu / błędu (PR #12; zbudowane, testy PASS; czeka na test w grze) | P1 | S | R-02 |
| ✅ | E-01 | Domyślny kodek H.264 sprzętowo, AV1/HEVC jako opcja (PR #19; DEC-1) | P1 | S | DEC-1 |
| 🧪 | UX-02 | Kreator pierwszego uruchomienia: skrót, dźwięk, folder + bufor, jakość (PR #41; zrzuty stron OK, przejście w aplikacji NOT TESTED) | P1 | M | R-01, R-05, E-04 |
| 🧪 | D-01a | Nieznana aplikacja na pełnym ekranie (bez paska tytułu) → pytanie „To gra — nagrywaj / Nigdy” w widoku Gier, zapamiętywane w configu (PR #61; w grze NOT TESTED) | P1 | M | R-04 |
| 🧪 | D-01b1 | Gry z GOG i Ubisoft Connect (rejestr) w katalogu (PR #62; na Eryk-PC brak takich gier → 0, wykrywanie NOT TESTED) | P1 | M | T-02 |
| 🧪 | D-01b2 | EA app / Battle.net / Xbox (MSIX `GetPackageFamilyName`; [PR #89](https://github.com/9Erza/PlayTape/pull/89)) | P2 | M | D-01b1 |
| ✅ | D-02 | Mniej fałszywych trafień (Steam tools, LoL client, javaw, crash handlery) (PR #13; testy PASS) | P2 | S | — |
| 🧪 | L-01 | Skan biblioteki w tle: lista plików od razu, ffprobe asynchronicznie (max 2), zapis/odświeżenie partiami co 500 ms (PR #64; 200 plików: 22 ms; duży folder u właściciela NOT TESTED) | P1 | M | R-04 |
| 🧪 | L-02a | Nazwy klipów z grą i datą (przełącznik w Ustawieniach → Nagrywanie) (PR #48; zmiana nazwy w grze NOT TESTED) | P2 | S | R-04 |
| 🧪 | L-02b | Opcjonalne foldery per gra (domyślnie wył.), indeks przez `QSaveFile` z pełnymi metadanymi (Smart Clips przeżywają restart), kategoria „inne” jako klucz lokalizacji + migracja (PR #67; przeniesienie po zapisie w grze NOT TESTED) | P2 | M | L-02a |
| 🧪 | L-06 | Eksport „Do udostępnienia” (Discord ≤10/50 MB) + „Kopiuj plik” po eksporcie (PR #47; polecenie ffmpeg sprawdzone ręcznie: 56 s → 5,4 MB) | P2 | M | E-01 |
| 🧪 | UX-07a | Skrót „Zapisz krótki klip” (Shift+F8, ostatnie 30 s; pełny zapis do Kosza po udanym cięciu) (PR #49; polecenie ffmpeg sprawdzone, w grze NOT TESTED) | P2 | M | R-01 |
| 🧪 | UX-07b | Limit rozmiaru biblioteki (domyślnie wył.): najstarsze nie-ulubione → Kosz tylko gdy Windows naprawdę je przeniesie; podgląd w Ustawieniach (PR #68; przeniesienie do Kosza w realnym użyciu NOT TESTED) | P2 | M | L-02 |
| 🧪 | I-01a | Lokalizacja: biblioteka klipów (`clip_library_widget.cpp`) + prawdziwy skrót w pustym stanie zamiast „Alt+0” (PR #52) | P1 | S | T-05 |
| 🧪 | I-01b | Lokalizacja: strona Ustawienia → Nagrywanie (~40 napisów) (PR #53) | P1 | S | I-01a |
| 🧪 | I-01c | Lokalizacja: widok Gier i karta ostatniego klipu; usunięte nieprawdziwe „64-bit Direct3D 11/12” i „Alt+0” na sztywno (PR #54) | P1 | S | I-01a |
| 🧪 | I-01d | Lokalizacja: edytor klipów i menu w zasobniku (Qt `tr()` bez tłumaczeń → `tr_text`); usunięte nieprawdziwe „(1080p60)” i „Alt+0” w menu tray (PR #56) | P1 | S | I-01a |
| 🧪 | I-01e | Lokalizacja: strony Ustawień Aplikacja, Diagnostyka, Smart Clips, Skróty (PR #57) | P1 | S | I-01a |
| 🧪 | I-01f | Lokalizacja: główne okno (menu ⋮, nawigacja Ustawień, tytuły stron, stany przechwytywania, komunikaty zapisu); usunięte zmyślone „[1920x1080]” w stanie obrazu (PR #58) | P1 | S | I-01a |
| 🧪 | I-01g | Lokalizacja: powiadomienia w zasobniku (`NotificationManager`) (PR #59) | P1 | S | I-01a |
| 🧪 | I-01 | Pozostałe teksty UI w lokalizacji + `check-locale.py --strict` (PR #52–#59, #69–#71; 0 twardych polskich tekstów, CI z `--strict`; przełączenie OBS na English u właściciela NOT TESTED) | P1 | L | T-05 |
| ✅ | UX-06 | „Klasyczny OBS” tylko w trybie zaawansowanym (nawigacja) i w Ustawienia → Aplikacja (PR #37) | P2 | S | A-04 |
| 🧪 | UX-03 | Zapis szkicu ustawień nagrywania ([PR #107](https://github.com/9Erza/PlayTape/pull/107)) | P2 | M | A-01, I-01 |
| ✅ | UX-04..05 | Dopracowanie układu (ucięte napisy, CTA); naprawione ucinanie i „duch” stopki w Ustawieniach, etykieta Diagnostyka ([PR #116](https://github.com/9Erza/PlayTape/pull/116)) | P2 | M | A-01, I-01 |
| ✅ | SC-04 | Polling LoL tylko podczas meczu (PR #11; provider startuje na sesji `League of Legends.exe`, stop po wyjściu) | P2 | S | R-04 |
| 🧪 | AU-02 | Ostrzeżenie o podwójnym dźwięku gry przy włączonym dźwięku systemu (PR #15; opcja przechwytywania Discorda do weryfikacji) | P2 | S | AU-01 |
| 🧪 | A-04 | Studio jako tryb zaawansowany (ukryte domyślnie, przełącznik w Ustawieniach) (PR #21) | P2 | M | DEC-8, A-01d3 |

## M9 — Lekkość i wydajność

| Stan | ID | Zadanie | Prio | Rozm. | Zależy od |
|---|---|---|---|---|---|
| ✅ | P-01a | Skrypt pomiaru FPS/frametime (`scripts/measure-fps.ps1`, PresentMon) (PR #14; składnia PowerShell OK) | P2 | S | — |
| ⬜ 👤 | P-01 | Pomiar wpływu na FPS w CS2 (dziś **NOT TESTED**) | P1 | — | P-01a |
| ⬜ | B-01 | Wariant „slim”: inwentaryzacja [`B01_SLIM_INVENTORY.md`](B01_SLIM_INVENTORY.md) gotowa; CEF zostaje (DEC-3), decyzja o komponentach i pomiar RAM/startu przed nami | P2 | M | DEC-3 |
| ✅ | PKG-01 | Higiena paczki: wykluczone wszystkie `*-test.exe`, verify sprawdza ZIP i instalację ([PR #124](https://github.com/9Erza/PlayTape/pull/124)) | P2 | S | C-06 |
| 🧪 | P-02 | Zero wybudzeń w zasobniku (timer UI zatrzymany; czeka na pomiar właściciela) (PR #16) | P3 | S | C-04 |
| ✅ | PERF-01a | Seek 4K AV1 poza wątkiem UI; max przerwa UI podczas seeku 6 ms, seek 905 ms, benchmark przed/po ([PR #132](https://github.com/9Erza/PlayTape/pull/132)) | P1 | M | PLAY-01 |
| ✅ | PERF-01b | Dekodowanie odtwarzania poza wątkiem UI: kolejka 3 klatek + 1 s PCM, max UI gap 4K AV1 6 ms ([PR #133](https://github.com/9Erza/PlayTape/pull/133)) | P1 | M | PERF-01a |
| 🧪 | C-06 | Podpisane binaria hooka z oficjalnego OBS: hash + Authenticode w pakowaniu i weryfikacji ([PR #118](https://github.com/9Erza/PlayTape/pull/118)); test anti-cheat właściciela **NOT TESTED** | P1 | M | — |
| ✅ | U-04 | Weryfikacja filtra wyjątków vs crash handler OBS: `--playtape-test-crash` w dev buildzie tworzy log OBS i minidump PlayTape ([PR #117](https://github.com/9Erza/PlayTape/pull/117)) | P2 | S | U-03 |
| 🧪 | DEV-02 | Flaga testu awarii tylko w dev buildzie i tylko w profilu portable; release bez stringów flagi ([PR #121](https://github.com/9Erza/PlayTape/pull/121)); uruchomienie crashu **NOT TESTED** | P2 | S | U-04 |

## M10 — Wydanie publiczne

Pierwszy publiczny kandydat to `0.20.0-alpha.1` dla Windows 11 x64, jako
instalator. [Plan i bramy wydania](INITIAL_RELEASE_PLAN.md) · [Kolejka dla OpenCode](OPENCODE_INITIAL_RELEASE.md)

| Stan | ID | Zadanie | Prio | Rozm. | Zależy od |
|---|---|---|---|---|---|
| ⬜ ❓ | REL-01 | Repo publiczne / dostępność źródeł (GPL) | P1 | — | DEC-5 |
| ⬜ 👤 | REL-02 | Podpis kodu (certyfikat) | P1 | — | — |
| 🧪 | REL-09 | Oddzielona dystrybucja instalatora i pełny numer prerelease ([PR #142](https://github.com/9Erza/PlayTape/pull/142)); staging, instalator i statyczna weryfikacja lokalnie PASS, odbiór w VM otwarty | P0 | M | E-03 |
| 🧪 | REL-10 | Czysty Windows: instalacja, pierwszy start, aktualizacja i deinstalacja z zachowaniem danych ([PR #143](https://github.com/9Erza/PlayTape/pull/143)); kod i testy PASS, VM otwarte | P0 | M | REL-09 |
| 🧪 | REL-11 | Pierwsze nagranie, powtórka i eksport z wersji zainstalowanej ([PR #144](https://github.com/9Erza/PlayTape/pull/144)); test syntetyczny PASS, rzeczywiste 10/50 MB otwarte | P0 | M | REL-10 |
| 🧪 | REL-12 | Instalator bez operacji w katalogach gier; jawne zarządzanie integracją ([PR #145](https://github.com/9Erza/PlayTape/pull/145)); kod i guard PASS, VM otwarte | P0 | M | REL-09 |
| 🧪 | REL-14 | Próbnik Intel Quick Sync w instalatorze ([PR #148](https://github.com/9Erza/PlayTape/pull/148)). Enkodowanie na GPU Intel do sprawdzenia | P0 | S | REL-09 |
| 🧪 | REL-15 | Awaryjny eksport programowy ([PR #149](https://github.com/9Erza/PlayTape/pull/149)). Presety 10/50 MB zweryfikowane w teście widżetu, odbiór w produkcyjnej sesji otwarty | P0 | S | REL-11 |
| 🧪 | REL-16 | Sprzętowe enkodery w pakiecie i kreatorze, Lekka 720p30 ([PR #150](https://github.com/9Erza/PlayTape/pull/150)). Testowane na AMD; NVIDIA i Intel do sprawdzenia | P0 | M | REL-09 |
| 🧪 | REL-17 | Zintegrowany kandydat pierwszej alfy, README, źródła i scenariusz odbioru | P0 | M | REL-01, REL-09–16 |
| 🧪 | REL-13 | Informacje o aktualizacjach alpha, materiały i publiczne pobranie ([PR #146](https://github.com/9Erza/PlayTape/pull/146)); komunikat i materiały gotowe, publikacja po decyzjach REL-01/REL-02 | P1 | M | REL-01, REL-02, REL-10..12 |
| ✅ | REL-03 | GitHub Releases + `scripts/release.ps1` (paczki, SHA-256, notatki z `STATUS.md`) (PR #17; składnia PowerShell OK) | P1 | M | E-03 |
| 🧪 | REL-04 | Aktualizacje opt-in „tylko powiadomienie” przez GitHub Releases (PR #42 + #43 backend TLS; zapytanie HTTPS sprawdzone: GitHub odpowiada 404, bo repo prywatne) | P0* | M | DEC-6 |
| ✅ | REL-04b | Usunięty martwy kod instalatora aktualizacji i atrapa weryfikacji podpisów (PR #44) | P1 | S | REL-04 |
| 🧪 | REL-05 | README + strona „Prywatność” (PR #18; zrzuty ekranu i przewodnik PL/EN do uzupełnienia) | P2 | S | UX-03..06 |
| 🧪 | REL-06 | Dokumentacja zgodna z kodem (ARCHITECTURE/DEVELOPMENT, PR #18; zrzuty ekranu do uzupełnienia) | P2 | M | A-01 |
| ✅ | REL-07 | Propozycja trybu awaryjnego po 2 awariach (`SAFE_MODE_PROPOSAL.md`, PR #18) | P3 | S | — |

\* P0 przed udostępnieniem jakiejkolwiek funkcji aktualizacji przez sieć.

## M12 — Jakość premium i QoL

Cel: dopracowany produkt (poziom Medal/ShadowPlay), który nie przypomina OBS. Każdy PR z UI ma zrzuty.

| Stan | ID | Zadanie | Prio | Rozm. | Zależy od |
|---|---|---|---|---|---|
| ✅ | T-06 | `--ui-tour`: automatyczne zrzuty wszystkich widoków dla agentów (PR #35, docs PR #36; 18 PNG, czyste wyjście, kod 0) | P1 | M | — |
| ✅ | T-07 | Testy Windows bez skanowania launcherów, uchwytów obcych okien i zapisu znacznika awarii w profilu użytkownika | P1 | S | — |
| 🧪 | L-10 | Szybkie akcje na klipie: kopiuj plik do schowka, przeciąganie, dwuklik = odtwórz, prawy przycisk = menu (PR #32; kopiowanie sprawdzone, przeciąganie do Discorda NOT TESTED) | P1 | S | — |
| ✅ | T-05b | (PR #33) `check-locale.py` wykrywa zduplikowane klucze (np. `PlayTape.Clips.Delete` dwa razy w obu plikach) i je usuwa | P2 | S | — |
| 🧪 | ED-01a | Edytor: J/K/L, klatka po klatce (`,` `.`), przyciski nie zabierają fokusu, legenda skrótów (PR #34; zbudowane, w aplikacji NOT TESTED) | P1 | S | — |
| ✅ | ED-01b | Edytor: szacowany rozmiar wyniku na żywo, krótsza linia zakresu (PR #46) | P1 | S | ED-01a |
| ✅ | ED-03 | Pasek klatek na osi czasu edytora: naprawiony wzorzec nazw ffmpeg (nigdy nie powstawał), 8 klatek ze środka kafelków przez osobne seeki (PR #65) | P1 | S | — |
| 🧪 | ED-01c | Edytor: zoom osi czasu kółkiem myszy (Ctrl+kółko, wokół kursora), przewijanie kółkiem, pasek widocznego fragmentu, odtwarzanie przewija widok (PR #66; test widgetu z syntetycznymi zdarzeniami; myszą u właściciela NOT TESTED) | P2 | M | ED-01b |
| 🧪 | UX-11 | Uporządkowany nagłówek: jedna kompaktowa pigułka stanu, gra tylko gdy działa, skrót tylko na przycisku zapisu (PR #60; stan „w grze” NOT TESTED) | P1 | S | UX-09 |
| ✅ | L-08a | Biblioteka: siatka rozłożona na całą szerokość i wyśrodkowana (PR #31) | P1 | S | L-07 |
| ✅ | L-08b | Biblioteka: nagłówki „Dziś / Wczoraj / Ostatnie 7 dni / 30 dni / Wcześniej” przy sortowaniu po dacie (PR #45) | P1 | M | L-08a |
| 🧪 | L-08c | Biblioteka: ikona gry przy nazwie gry na karcie klipu (z exe, zapamiętywana przy zapisie klipu) (PR #51; wygląd sprawdzony na ikonie CS2, zapamiętywanie w grze NOT TESTED) | P2 | S | L-08b |
| 🧪 | UX-12 | Toast „Klip zapisany” nad grą bez kradzieży fokusu, przełącznik w Ustawieniach (PR #40; zrzut toastu OK, w grze NOT TESTED) | P1 | M | — |
| 🧪 | ED-02 | Eksport z presetami „Do udostępnienia” w edytorze (razem z L-06, PR #47) | P1 | M | L-06 |
| ✅ | DEV-01 | „Doktor kompozycji” i skróty demo tylko w buildzie `PLAYTAPE_DEV_TOOLS`; usunięty zepsuty capture suite M4-F3 (zastąpiony `--ui-tour`) (PR #80; build dev skompilowany) | P2 | S | — |
| ✅ | UX-14a | `--ui-tour` zapisuje też dialogi (O programie, brak źródeł, usuwanie, eksport diagnostyki, awaria); naprawione: data „1 1” i nieaktualny commit w „O programie”/raporcie (git info generowane przy buildzie), zepsuty „Stan ogólny” w raporcie (regresja z #71) (PR #72) | P1 | S | — |
| ✅ | CL-01 | Usunięcie martwego kodu w `playtape-core` (28 metod bez wywołań) (PR #75) | P2 | S | — |
| ✅ | CL-02 | Usunięte pozostałości CI/zasad projektu OBS, stare raporty w `docs/playtape/archive/`, brak twardych ścieżek do folderu repo (PR #76) | P2 | S | — |
| 🧪 | N-01 | Nieudany zapis powtórki (odrzucony, wyjątek, timeout OBS) → dźwięk błędu, toast „Nie udało się zapisać klipu” nad grą, tray (PR #78; w grze NOT TESTED) | P1 | S | — |
| 🧪 | N-02 | Utrata działającego przechwytywania w grze → dźwięk błędu, toast „Utracono obraz gry”, tray (debounce 60 s; nie przy grze, która nigdy się nie podłączyła) (PR #79; w grze NOT TESTED) | P2 | S | — |
| 🧪 | SC-07 | Wyłączenie Smart Clips CS2 usuwa `gamestate_integration_playtape.cfg`; deinstalator też (tylko nasz plik) (PR #81; deinstalacja NOT TESTED) | P2 | S | — |
| ✅ | UX-15a | Strona Skróty mieści akcje przy 1280×720 ([PR #82](https://github.com/9Erza/PlayTape/pull/82), zrzuty 1280 i 1920) | P2 | S | — |
| ✅ | REL-08 | Wersja 0.19.0, portable i instalator, weryfikacja PASS ([PR #83](https://github.com/9Erza/PlayTape/pull/83)) | P1 | S | — |
| 🧪 | UX-14b | Własne okna scen w Studio i uporządkowanie dostępu do Classic | P1 | S | UX-06 |
| 🧪 | UX-14c | Informacja o błędzie dodawania kamery lub nakładki URL | P1 | S | UX-14b |
| 🧪 | UX-14d | Komunikaty o błędach nagrywania i bufora | P1 | S | UX-14c |
| 🧪 | UX-14e | Okna właściwości i filtrów w stylu PlayTape | P1 | S | UX-14d |
| 🧪 | UX-14f | Kliknięcie błędu w zasobniku przywraca PlayTape ([PR #112](https://github.com/9Erza/PlayTape/pull/112)) | P1 | S | UX-14d |
| 🧪 | UX-14 | Tożsamość aplikacji w normalnym użyciu (sceny, źródła, błędy wyjść, właściwości i filtry) | P1 | M | UX-14e |
| 🧪 | STUDIO-02 | Czytelne akcje zarządzania scenami przy małej szerokości ([PR #113](https://github.com/9Erza/PlayTape/pull/113)) | P1 | S | STUDIO-01, UX-14e |
| 🧪 | STUDIO-03 | Czytelny stan wybranego źródła przy małej szerokości i 125% Qt ([PR #114](https://github.com/9Erza/PlayTape/pull/114)) | P2 | S | STUDIO-02 |
| ✅ | STUDIO-04 | Czytelne Studio bez źródeł przy małej wysokości; podgląd tylko w Studio, motyw Właściwości/Filtry, odtwarzacz ([PR #115](https://github.com/9Erza/PlayTape/pull/115)) | P2 | S | STUDIO-03 |
| 🧪 | S-01 | Podsumowanie sesji po wyjściu z gry (PR #39; testy liczenia i formatowania PASS; powiadomienie w grze NOT TESTED) | P2 | S | — |
| 🧪 | UX-13 | Znacznik momentu: skrót Ctrl+F8 „Oznacz moment” (toast w grze), najnowszy znacznik z okna klipu trafia na oś edytora; także w krótkim klipie (PR #73; w grze NOT TESTED) | P2 | M | L-02 |
| ✅ | L-09 | Podgląd po najechaniu na kartę klipu ([PR #85](https://github.com/9Erza/PlayTape/pull/85)) | P2 | M | L-07 |
| 🧪 | L-11 | Brakujące pliki znikają z biblioteki i liczników, odzyskany plik zachowuje metadane ([PR #137](https://github.com/9Erza/PlayTape/pull/137)) | P1 | S | L-10 |
| 🧪 | UX-15 | Skalowanie Qt 100–200% i testy klawiatury ([PR #106](https://github.com/9Erza/PlayTape/pull/106)). Fizyczna macierz w QA-01 | P2 | M | A-01e |
| ✅ | P-03 | Skrypt pomiaru startu i RAM w idle `scripts/measure-idle.ps1` (PR #50; pierwszy pomiar w STATUS) | P2 | S | T-06 |
| ✅ | UX-16 | Zawężone style kontenerów (edytor, O programie, usuwanie klipu, Studio, karta ostatniego klipu) — koniec ramek wokół etykiet (PR #38) | P2 | S | UX-10 |
| ✅ | UX-16b | Karty wskazówek i banner przechwytywania w widoku Gier bez ramek wokół etykiet (PR #55) | P2 | S | UX-16 |
| 🧪 | UI-01 | Checkmarka w checkboxach ciemnego motywu i źródłowych dialogów ([PR #122](https://github.com/9Erza/PlayTape/pull/122)); odbiór wizualny **NOT TESTED** | P2 | S | UX-10, UX-14e |

## M11 — Premium (później)

Tylko po M10 i decyzji DEC-7. Zgodnie z GPL: usługi sieciowe lub osobny proces, nigdy zamknięty
moduł w aplikacji; funkcje lokalne zawsze darmowe. Szczegóły w `BACKLOG.md`.

## Zrobione wcześniej (M1–M5)

Historia etapów: `STATUS.md` → „Historia wersji” i raporty `M1A_*.md` … `M5F_*.md`.
