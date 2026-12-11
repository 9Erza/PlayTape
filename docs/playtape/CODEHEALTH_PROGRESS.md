# Postęp refaktoryzacji CodeHealth (etap II, od 2026-12-11)

Dokument roboczy: pozwala wznowić pracę po kompakcji kontekstu. Raport audytu i bazowe oceny:
[`AUDIT_2026-12-11_CODEHEALTH.md`](AUDIT_2026-12-11_CODEHEALTH.md). Zasady: `AGENTS.md` → „Code Health”.
Zakres: tylko kod autorski PlayTape, nie upstream OBS. Ocena = `code_health_score` (CodeScene MCP, lokalnie), nie ocena całego repo.

## Zrobione

| ID | PR | Pliki | Code Health przed → po | Co usunięto | Weryfikacja |
|---|---|---|---|---|---|
| QA-08a | [#184](https://github.com/9Erza/PlayTape/pull/184) | `playtape_workspace.cpp`, nowy `workspace_startup.cpp` | 2,15 → 2,68 (`initialize`: cc 97 → 13, 320 → 75 linii); nowy plik 8,75 | `initialize` rozbite na `connect_*_signals`, `schedule_*` i tablicę flag automatyzacji | `agent-check -TourOffscreen` GREEN, kompilacja z `PLAYTAPE_DEV_TOOLS`, `safeguard` passed |
| QA-09b | [#194](https://github.com/9Erza/PlayTape/pull/194) | `recording_page.cpp` (**3,28 → 9,24**), nowe `recording_page_load.cpp` / `_apply.cpp` (10), `recording_draft.hpp`, `logic/resolution_choice.*` | `apply_draft` cc 47 → małe kroki (`prepare_apply`, `plan_settings`, `start_apply`, `finish_apply`), `load_from_profile` cc 33, `on_display_changed` 26, `apply_quick_preset` 23 (5 arg. → `QuickPreset`), `update_summary` 16 | decyzje o etykietach/wyborze rozdzielczości i parzystości wymiarów w `logic/` z testami (7 grup PT_CHECK); 5 twardo zakodowanych polskich etykiet rozdzielczości → klucze `PlayTape.Rec.Res*` (EN+PL) | `agent-check -TourOffscreen` GREEN, zrzuty Nagrywanie + kreator 0 px różnicy, safeguard passed |
| QA-09a | [#193](https://github.com/9Erza/PlayTape/pull/193) | `views/settings/recording_page.cpp` (3,28), nowe `recording_page_build.cpp`, `recording_page_folder.cpp` | konstruktor 358 linii → 10 małych funkcji budujących; `prepare_output_folder`/`set_output_folder` cc 10 → poniżej progu; plik 1093 → ~600 LoC | etykiety/combo/checkboxy przez wspólne pomocniki; zdublowany komunikat „nie katalog”/„brak zapisu” i test „folder deweloperski” w jednym miejscu; `limit_preview_text` wydzielony; ratchet inline-stylów 184 → 171 | `agent-check -TourOffscreen` GREEN, zrzuty strony Nagrywanie identyczne (0 px różnicy), safeguard passed |
| QA-08i | [#192](https://github.com/9Erza/PlayTape/pull/192) | `playtape_workspace.cpp` (8,50 → **10,0**), `plugin_main.cpp` | `initialize` cc 13/75 linii, `teardown` cc 9, `should_start_hidden` 6 arg., 2 złożone warunki → wszystko poniżej progów | `locate_host_widgets`, `install_view_menu_action`, `wants_classic_ui`, `teardown_host_window/instance`, struktura `StartVisibility` + `start_hidden_requested` (usuwa zdublowane budowanie 6 argumentów w `plugin_main.cpp`) | `agent-check -TourOffscreen` GREEN, test `should_start_hidden` zaktualizowany (te same 7 przypadków), safeguard passed |
| QA-08h | [#191](https://github.com/9Erza/PlayTape/pull/191) | `playtape_workspace.cpp`, nowe `workspace_notifications.cpp`, `ui_state_snapshot.hpp`; `workspace_chrome.cpp`, `workspace_status.cpp`, `views/games_view.cpp` | `eventFilter` cc 15, `apply_ui_state_snapshot` (9 arg., cc 12), `show_output_error` 11, `on_toggle_replay_clicked` 10, `on_notification_clicked` 9 → poniżej progu; `GamesView::apply_snapshot` 9 arg. → struktura (6,67 → patrz safeguard) | banery w osobnym pliku, `UiStateSnapshot` zamiast 9 argumentów, pigułka przechwytywania bez kopii w snapshot, 4 martwe klucze lokalizacji usunięte (CapActive/Connecting/Background/Error) | `agent-check -TourOffscreen` GREEN (snapshot „gra wykryta” bez zmian), `safeguard` passed |
| QA-08g | [#190](https://github.com/9Erza/PlayTape/pull/190) | `playtape_workspace.cpp`, nowy `workspace_views.cpp` | plik główny 4,97 → 6,80 (969 linii, 74 funkcje: poniżej progów rozmiaru); nowy plik 10,0 | `setup_settings_view` (142 linie, cc 11) → po metodzie na stronę ustawień, `make_scroll_page` jako funkcja; `setup_studio_view` w 3 grupach sygnałów | `agent-check -TourOffscreen` GREEN, `safeguard` passed |
| QA-08f | [#189](https://github.com/9Erza/PlayTape/pull/189) | `playtape_workspace.cpp`, nowy `workspace_chrome.cpp` | plik główny 1514 → 1211 linii | `setup_ui` (105), `setup_header` (102), `setup_nav_rail` (80 linii) → krótkie kroki (banery, menu nagłówka, przyciski szyny z jednej funkcji, skróty F1–F6); usunięty duplikat „najnowsze nagranie w edytorze” (F6 i `--tab-editor`) | `agent-check -TourOffscreen` GREEN, `safeguard` passed |
| QA-08e | [#188](https://github.com/9Erza/PlayTape/pull/188) | `playtape_workspace.cpp`, nowy `workspace_scenes.cpp` | plik główny 4,03 → 4,97 (1797 → 1514 linii); nowy plik 10,0 | sceny i źródła OBS (lista, wybór, dialogi, przyciski): `refresh_sources_list` cc 15, `on_source_item_selected` zagnieżdżenie 4, 3 złożone warunki scen, 4 niemal identyczne handlery elementów | `agent-check -TourOffscreen` GREEN, `safeguard` passed |
| QA-08d | [#187](https://github.com/9Erza/PlayTape/pull/187) | `playtape_workspace.cpp`, nowy `workspace_navigation.cpp` | plik główny 1888 → 1797 linii; `switch_tab` cc 18, `set_preview_display_enabled` cc 21 → poniżej progu | nawigacja: tablica przycisków szyny, `apply_studio_visibility`, `refresh_tab_content`; podgląd: `studio_preview_possible`, `show_preview_in_obs`, `update_preview_toggle` | `agent-check -TourOffscreen` GREEN, `safeguard` passed |
| QA-08c | [#186](https://github.com/9Erza/PlayTape/pull/186) | `playtape_workspace.cpp`, nowy `workspace_status.cpp` | plik główny: 2044 → 1888 linii, średnia cc 4,18 → 3,87; nowy plik ≈9 | `update_capture_status_ui` (cc 25, zagnieżdżenie 5), `apply_replay_state_ui` (cc 11): tablice wyglądu pigułek, predykaty wideo; zapadka stylów 197 → 192 | `agent-check -TourOffscreen` GREEN, `safeguard` passed |
| QA-08b | [#185](https://github.com/9Erza/PlayTape/pull/185) | `playtape_workspace.cpp`, nowy `workspace_mode.cpp` | 2,68 → (patrz niżej); nowy plik 9,38 | `set_playtape_mode` (cc 43, 132 linie) → `enter/leave_playtape_mode` + 6 krótkich metod (kanwa OBS, okno hosta, pasek/menu/dock) | `agent-check -TourOffscreen` GREEN, `safeguard` passed |
| UI-03a | [#183](https://github.com/9Erza/PlayTape/pull/183) | `audio_mixer_card.cpp`, `theme/playtape.qss`, `pt_style.hpp`, `scripts/check-ui-styles.py` | 7,81 → 7,92 | 43 style inline → klasy QSS, `set_pt_class`, zapadka stylów w `agent-check` | `agent-check -TourOffscreen` GREEN, zrzuty miksera bez różnic |

## Do zrobienia (kolejność)

1. `recording_page.cpp` (3,28), `native_video_player.cpp` (4,06; `load` cc 41), `clip_library_widget.cpp` (5,19), `clip_editor_widget.cpp` (5,28). `playtape_workspace.cpp` jest zamknięty (10,0). `plugin_main.cpp` `setup_playtape_ui` (116 linii) po QA-08.
2. `clip_index_manager.cpp` (4,44).
3. QA-07 `capture_state_manager.cpp` (4,59), `replay_controller.cpp` (4,94): najpierw testy decyzji w `logic/`.
4. `audio_manager.cpp`, `game_profile_manager.cpp`, `update_manager.cpp`, `recording_profile.cpp`.
5. Pozostałe pliki z audytu (131), wydajność, bezpieczeństwo, końcowy audyt i wpływ na alfę.

## Uwaga: CI w GitHub

Jedyny workflow (`playtape-logic.yml`) ma filtr `paths` (`logic/**`, locale, `check-locale.py`). PR, który nie dotyka tych ścieżek (np. #183, #184, #185), nie uruchamia żadnej kontroli: to zamierzone (AGENTS.md reguła 10, build Windows tylko lokalnie). Bramką jest `agent-check.ps1` GREEN; brak kontroli GitHub nie jest traktowany jako zaliczenie.

## Następny krok

Zobacz pierwszy wiersz „Do zrobienia”.

**Known tour flake (observed during QA-08g):** one `-TourOffscreen` run showed the replay pill as "Błąd konfiguracji" on the Games page; a re-run of identical code was normal. The replay controller can reach `Error` in the OBS-less tour before the screenshot (timing). Treat one-off differences in header/status text as flake only after re-running.
