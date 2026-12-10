# PlayTape — Plan 2026-12 (archiwum)

> Przeniesione 2026-12-10, gdy wszystkie pozycje były ✅/🧪. Pozycje 🧪 czekają na test właściciela
> (`MANUAL_TEST_CHECKLIST.md`). Bieżący plan: [`../ROADMAP.md`](../ROADMAP.md).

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
