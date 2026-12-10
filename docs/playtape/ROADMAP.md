# PlayTape — Roadmapa

> Aktualizacja: 2026-12-10 (audyt i plan 2026-12, DOC-01). Pierwotnie po audycie [`AUDIT_2026-11-27.md`](AUDIT_2026-11-27.md).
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
| 2 | ✅ | DEV-03 | `agent-check.ps1`: nie zabija PlayTape właściciela, niski priorytet, `-Jobs`, `-Tour` tylko z `-AllowWindows` ([PR #153](https://github.com/9Erza/PlayTape/pull/153)) | P0 | S | Windows | — |
| 3 | ✅ | L-12 | Pozostałe ścieżki UTF-8 bez `to_path` (zapis klipu, Steam VDF, Epic) ([PR #153](https://github.com/9Erza/PlayTape/pull/153)) | P1 | S | Windows | — |
| 4 | ✅ | T-08 | CI: `-Werror` + ASan/UBSan dla logiki | P1 | S | Linux | — |
| 5 | 🧪 | PERF-03 | Zapis klipu bez `ffprobe`/Kosza na wątku UI (zostaje próba w grze) | P1 | M | Windows | GIT-01 |
| 6 | ✅ | T-09 | Parsery GSI/ffprobe/Releases w `playtape-logic` + testy brzegowe ([PR #159](https://github.com/9Erza/PlayTape/pull/159)) | P1 | M | Linux | T-08 |
| 7 | ✅ | DEV-04 | Tour `offscreen` bez okien na pulpicie (`-TourOffscreen`, [PR #160](https://github.com/9Erza/PlayTape/pull/160)) | P1 | M | Windows | DEV-03 |
| 8 | 🧪 | A-02b | Potok „po zapisie klipu” z workspace do `core/` (zostaje zapis w grze, [PR #162](https://github.com/9Erza/PlayTape/pull/162)) | P2 | M | Windows | PERF-03 |
| 9 | 🧪 | PERF-04 | Tryb oszczędny także przy minimalizacji (zostaje pomiar idle, [PR #163](https://github.com/9Erza/PlayTape/pull/163)) | P2 | S | Windows | — |
| 10 | ✅ | DOC-01 | Lżejsze STATUS/ROADMAP/ARCHITECTURE dla agentów ([PR #157](https://github.com/9Erza/PlayTape/pull/157)) | P2 | S | Linux | GIT-01 |
| 11 | 🧪 | R-08 | Ostrzeżenie o miejscu na dysku przed startem bufora (zostaje toast w grze, [PR #158](https://github.com/9Erza/PlayTape/pull/158)) | P3 | S | Linux+Windows | — |
| 12 | 🧪 | SC-08 | Smart Clips dla Dota 2 przez GSI (zostaje test w grze, [PR #165](https://github.com/9Erza/PlayTape/pull/165)) | P3 | M | Linux+Windows | T-09 |
| 13 | ✅ | BUILD-01 | Świeży build przechodzi na MSVC 19.52 bez ręcznej flagi | P1 | S | Windows | — |
| 14 | 🧪 | L-13 | Ostrzeżenie o dysku po zapisie klipu: ścieżka UTF-8 i klik w powiadomienie (zostaje dymek na żywo, [PR #164](https://github.com/9Erza/PlayTape/pull/164)) | P2 | S | Windows | — |
| 15 | ✅ | DEV-05 | Tour nie otwiera okien Właściwości/Filtry z OBS (martwy kod usunięty, [PR #167](https://github.com/9Erza/PlayTape/pull/167)) | P3 | S | Windows | DEV-04 |
| 16 | ✅ | DEV-06 | `agent-check.ps1` sam znajduje `cmake`, bez niego jest RED; testy logiki T-09 kompilują się na MSVC ([PR #161](https://github.com/9Erza/PlayTape/pull/161)) | P0 | S | Windows | DEV-03 |
| 17 | ✅ | DEV-07 | Testy logiki na MSVC ze zgodnym preprocesorem (`/Zc:preprocessor`, C4129 jako błąd), [PR #166](https://github.com/9Erza/PlayTape/pull/166) | P2 | S | Windows | DEV-06 |

🔧 = kod gotowy w PR, nieskompilowany: agent z Windows uruchamia `agent-check.ps1`, przy GREEN scala i zmienia na ✅/🧪.

Bez zmian czekają na właściciela: M6-T, P-01 (FPS), REL-01 (repo publiczne), REL-02 (podpis), B-01 (DEC-3).

## Otwarte z wcześniejszych etapów

Zamknięte etapy M6–M12, „Przebudowa produktu” i „Po przebudowie” są w
[`archive/ROADMAP_2026-11.md`](archive/ROADMAP_2026-11.md) (pełne tabele z PR). Wszystkie ich pozycje 🧪
właściciel zaakceptował 2026-11-29; testy w grze zbiera [`MANUAL_TEST_CHECKLIST.md`](MANUAL_TEST_CHECKLIST.md).
Otwarte zostały tylko te pozycje:

| Stan | ID | Zadanie | Prio | Rozm. | Zależy od |
|---|---|---|---|---|---|
| ⬜ 👤 | M6-T | Świeży build z czystego klonu + test ręczny wg `MANUAL_TEST_CHECKLIST.md` | — | — | — |
| ⬜ 👤 | P-01 | Pomiar wpływu na FPS w CS2 (`scripts/measure-fps.ps1`), dziś **NOT TESTED** | P1 | — | — |
| ⬜ 👤 | UX-23 | Pełna ścieżka od gry do klipu i pomiary w prawdziwym środowisku | P1 | M | — |
| ⬜ | UX-24 | Paczki i podstrona po odbiorze UI | P2 | M | UX-23 |
| ⬜ | WIN-02 | Odbiór startu okna, zasobnika i przejścia do Classic (kod jest; zostaje test) | P1 | S | — |
| ⬜ ❓ | B-01 | Wariant „slim” ([inwentaryzacja](B01_SLIM_INVENTORY.md)); CEF zostaje | P2 | M | DEC-3 |
| ⬜ ❓ | REL-01 | Repo publiczne / dostępność źródeł (GPL) | P1 | — | DEC-5 |
| ⬜ 👤 | REL-02 | Podpis kodu (certyfikat) | P1 | — | — |
| ⬜ ❓ | M11 | Premium jako usługi (tylko po M10), karty w `BACKLOG.md` | P3 | — | DEC-7 |

Wydanie `0.20.0-alpha.1`: [plan i bramy](INITIAL_RELEASE_PLAN.md), [materiały](ALPHA_RELEASE_MATERIALS.md).

## Jak agent wybiera zadanie

1. Jeśli właściciel wskazał zadanie, rób to wskazane.
2. Inaczej: pierwszy wiersz ⬜ z tabeli „Plan 2026-12”, którego zależności są ✅/🧪 i którego kolumna
   „Gdzie” pasuje do twojej maszyny (Linux → tylko logika i Python; Windows → wszystko).
3. Gdy plan jest zrobiony: „Otwarte z wcześniejszych etapów” bez 👤 i ❓.
4. Karta w [`BACKLOG.md`](BACKLOG.md) (szukaj `### <ID>`) to definicja ukończenia. Rozmiar `L` dziel na
   podzadania (`A-01a`, `A-01b`) i rób po kolei.
5. Po zakończeniu w tym samym PR: `⬜` → `✅` (lub `🧪`, jeśli zostaje test właściciela) z linkiem do PR
   i wpis w `STATUS.md` → „Dziennik zmian”.
6. Nowy błąd: nowa karta w `BACKLOG.md` (kolejne wolne ID w obszarze) i wiersz w tabeli „Plan”.
   Nie naprawiaj go w niezwiązanym PR.

Legenda: ⬜ do zrobienia · ✅ zrobione · 🧪 zrobione, czeka na test właściciela · 🔧 kod w PR, nieskompilowany ·
👤 tylko właściciel · ❓ czeka na decyzję (`DEC-*` w `BACKLOG.md`) · Rozmiar: S / M / L.

## M11 — Premium (później)

Tylko po M10 i decyzji DEC-7. Zgodnie z GPL: usługi sieciowe lub osobny proces, nigdy zamknięty
moduł w aplikacji; funkcje lokalne zawsze darmowe. Szczegóły w `BACKLOG.md`.

## Historia

- Etapy M6–M12 (2026-11-27 … 2026-11-29): [`archive/ROADMAP_2026-11.md`](archive/ROADMAP_2026-11.md).
- Etapy M1–M5: `STATUS.md` → „Historia wersji” i raporty `archive/M1A_*.md` … `archive/M5F_*.md`.
