# Audyt Code Health (CodeScene) — 2026-12-11

Zakres: kod autorski PlayTape (`plugins/playtape-core`, `scripts/`, `installer/`). Kodu upstream OBS nie
oceniano pod kątem refaktoryzacji. Narzędzia: `analyze_change_set` względem bazy OBS `65c320b`,
`code_health_score` / `code_health_review` dla najsłabszych plików, lektura wskazanych funkcji.
Hotspotów i celów projektu z CodeScene nie pobierano (nie wybierano projektu).

## Wynik w skrócie

CodeScene zgłosił uwagi w 131 plikach autorskich. Najczęstsze: Complex Method (90 wpisów), Complex Conditional (72),
Large Method (65), Bumpy Road (51). To dług utrzymaniowy, nie lista błędów. Ocenę liczbową dostała tylko część plików.

| Plik | Przed | Po | Uwagi |
|---|---|---|---|
| `frontend/playtape_workspace.cpp` | 2,15 | — | `initialize` cc 97, 2 400+ linii kodu |
| `frontend/views/settings/recording_page.cpp` | 3,28 | — | konstruktor ~360 linii |
| `core/clip_index_manager.cpp` | 3,87 | **4,44** | QA-04 |
| `frontend/native_video_player.cpp` | 4,06 | — | `load` cc 41 |
| `core/capture_state_manager.cpp` | 4,59 | — | `tick`: zagnieżdżenie 7, bez testów z OBS |
| `core/replay_controller.cpp` | 4,94 | — | `handle_frontend_event` cc 41 |
| `core/audio_manager.cpp` | 5,17 | — | |
| `frontend/clip_library_widget.cpp` | 5,19 | — | |
| `frontend/clip_editor_widget.cpp` | 5,28 | — | |
| `core/game_catalog.cpp` | 5,41 | **8,15** | QA-05 |
| `core/hotkey_manager.cpp` | 5,80 | **7,61** | QA-03 |
| `core/game_profile_manager.cpp` | 6,01 | — | |
| `core/update_manager.cpp` | 6,76 | — | |
| `core/recording_profile.cpp` | 6,95 | — | |
| `core/lol_api_provider.cpp` | 7,91 | — | |
| `frontend/obs_frontend_gateway.cpp` | 7,97 | — | `event_to_string` to płaska tabela; zostawiona |

## Błędy znalezione przy okazji

| ID | Opis | Stan |
|---|---|---|
| QA-04 | Filtr dat w bibliotece liczył okna 24 h, a nagłówki grup dni kalendarzowe | naprawione, [#179](https://github.com/9Erza/PlayTape/pull/179) |
| QA-05 | Folder gry dodanej ręcznie łapał sąsiedni katalog o tym samym początku nazwy (utajone: aplikacja dodaje gry po exe) | naprawione, [#180](https://github.com/9Erza/PlayTape/pull/180) |
| QA-06 | Eksport paczki diagnostycznej może się nie udać, gdy proces odziedziczy `PSModulePath` z PowerShell 7 | otwarte; przyczyna to hipoteza |

## Świadomie nieruszone

- `CaptureStateManager::tick` i `ReplayController::handle_frontend_event`: ścieżki nagrywania, testy pomijają
  tam OBS; refaktoryzacja bez testu w grze jest ryzykowniejsza niż sam dług (QA-07).
- Konstruktory widoków i `playtape_workspace.cpp`: wymagają weryfikacji wizualnej; robić przy kartach UI (QA-08).
- Duże funkcje testowe: bramka CodeScene pilnuje tylko, żeby nie rosły; nowe przypadki idą do osobnych funkcji.

## Uwaga dla agentów

`agent-check.ps1` uruchamiaj wprost w PowerShell. Uruchomiony przez `pwsh` z bash dawał RED na 3 asercjach
eksportu diagnostyki, a wprost przechodził (patrz QA-06).
