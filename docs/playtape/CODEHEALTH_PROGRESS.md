# Postęp refaktoryzacji CodeHealth (etap II, od 2026-12-11)

Dokument roboczy, dopóki trwa refaktoryzacja; pozwala wznowić pracę. Bazowe oceny są na końcu. Zasady: `AGENTS.md` → „Code Health”.
Zakres: tylko kod autorski PlayTape, nie upstream OBS. Ocena = `code_health_score` (CodeScene MCP, lokalnie), nie ocena całego repo.

## Zrobione

| ID | PR | Pliki | Code Health przed → po | Co usunięto | Weryfikacja |
|---|---|---|---|---|---|
| QA-08a | [#184](https://github.com/9Erza/PlayTape/pull/184) | `playtape_workspace.cpp`, nowy `workspace_startup.cpp` | 2,15 → 2,68 (`initialize`: cc 97 → 13, 320 → 75 linii); nowy plik 8,75 | `initialize` rozbite na `connect_*_signals`, `schedule_*` i tablicę flag automatyzacji | `agent-check -TourOffscreen` GREEN, kompilacja z `PLAYTAPE_DEV_TOOLS`, `safeguard` passed |
| QA-14a | [#201](https://github.com/9Erza/PlayTape/pull/201) | `core/audio_manager.cpp` (**5,17 → 9,68**), nowe `audio_manager_sources.cpp`, `audio_manager_filters.cpp` | `ensure_sources` cc 20, `apply_voice_preset_locked` 17, `set_filter_enabled` 16 itd. → `ensure_{system,game,mic}_source_locked`, tablica filtrów, helpery `attach_volmeter/drop_*`; czyste reguły audio (nazwy filtrów, routing ścieżek, poziomy dB, PTT/PTM) w `logic/audio_channels.hpp` | +1 grupa testów logiki; poprawki: miernik dźwięku systemowego podpina się ponownie po włączeniu, mikrofon zawsze dostaje miernik | `agent-check -TourOffscreen` GREEN, safeguard + analyze_change_set passed; **PR NIE ZMERGOWANY — czeka na test z mikrofonem/dźwiękiem gry**; **NOT TESTED** na sprzęcie |
| QA-13a | [#198](https://github.com/9Erza/PlayTape/pull/198) | `core/clip_index_manager.cpp` (**4,44 → 9,68**, 1278 → ~500 linii), nowe `clip_index_scan.cpp` (skan + kolejka ffprobe), `clip_index_thumbnails.cpp`, `clip_index_cleanup.cpp`, `clip_index_recycle.cpp` | `scan_directory` cc 26, `request_thumbnail` 22, `enforce_size_limit_async` 15, `start_next_probes` 14, `delete_clips` 14, `sort_clips` 13, `recycle_bin_accepts` 9 → małe funkcje; sortowanie tablicą `kSortRules`; `SmartClipEvent` zamiast 8 argumentów `register_smart_clip`; `ThumbnailJob` | zachowanie bez zmian; 2 drobne poprawki: powiadomienie o istniejącej miniaturze poza mutexem (brak ryzyka deadlocka z listenerem), `errorOccurred` miniatur tylko dla `FailedToStart` (bez podwójnego zwalniania slotu po crashu) | `agent-check -TourOffscreen` GREEN (testy biblioteki: skan, kolejka probe, usuwanie, limit rozmiaru); safeguard + analyze_change_set passed; **NOT TESTED**: Kosz Windows na prawdziwej bibliotece, duże foldery |
| QA-12a | [#197](https://github.com/9Erza/PlayTape/pull/197) | `clip_editor_widget.cpp` (**5,28 → 10,0**, 1023 → 481 linii), nowe `clip_editor_widget_build.cpp` / `_export.cpp` (10), `logic/editor_keys.*` (10) | `keyPressEvent` cc 26 → czysta logika `resolve_editor_key` w `logic/` (+3 grupy testów) i cienkie `perform_*_action`; `setup_ui` 320 linii → `build_header/screen/transport/timeline_panel/inspector/export_actions`; `on_export_clicked` cc 16 → `export_preconditions_met`, `fill_preset_options`, `begin_export_ui`; `export_failure_step/action` cc 14 → jedna tablica `kFailureTexts`; `load_clip`/`update_range_display`/badge → małe funkcje | skróty klawiszowe edytora mają testy jednostkowe niezależne od Qt (Linux CI) | `agent-check -TourOffscreen` GREEN; zrzut Edytor różni się tylko znacznikiem czasu klipu; safeguard + analyze_change_set passed; **NOT TESTED**: skróty na żywo, eksport z ffmpeg w grze |
| QA-11a | [#196](https://github.com/9Erza/PlayTape/pull/196) | `clip_library_widget.cpp` (**5,19 → 10,0**, 1080 → 271 linii), nowe `clip_library_widget_build.cpp` / `_grid.cpp` / `_selection.cpp` / `_demo.cpp` (wszystkie 10), `clip_library_internal.hpp` | `setup_ui` 227 linii → `build_header/filter_card/bulk_bar/grid_area/empty_state`; `apply_filters_and_rebuild_grid` cc 19, `relayout_grid` cc 19 → `capture/restore_scroll_anchor`, `show_empty_state`, `create_card`, `place_cards`, `begin_date_group`; `on_bulk_delete_clicked` 13, `set_selection_mode` 12 → małe kroki; fixture dema bez ścieżki z nazwą użytkownika | filtr dnia/grupy dat, zakotwiczenie scrolla, paginacja i zaznaczanie bez zmian | `agent-check -TourOffscreen` GREEN; zrzuty Klipy różnią się tylko znacznikami czasu klipów (szum wycieczki); safeguard + analyze_change_set passed; **NOT TESTED**: biblioteka z setkami klipów na żywo |
| QA-10a | [#195](https://github.com/9Erza/PlayTape/pull/195) | `native_video_player.cpp` (**4,06 → 9,68**), nowe `native_video_player_open.cpp` (10), `native_video_player_pipeline.cpp` (10), `native_video_player_internal.hpp` | `load` cc 41/147 linii → kroki `open_input`, `open_video_stream`, `try_open_hw_video`, `open_audio_stream`…; `read_video_frame` 22, `pipeline_loop` 16, `decode_frame_at` 15, `queue_audio` 14, `consume_pipeline` 13 → małe funkcje (`wait_for_work`, `decode_until`, `convert_audio`/`append_pcm`, `take_due_frames`) | nowy test `test_native_video_player.cpp`: odtwarzacz na klipie generowanym przez sam test (libavformat, bez ffmpeg.exe): load, play, seek, koniec, przeładowanie; działa w `--studio-layout-only` | `agent-check` GREEN, `--video-player-only` (audio/seek) 0 failures; **NOT TESTED**: prawdziwe urządzenie audio, dekodowanie sprzętowe D3D11, długie klipy z gry |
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

1. W otwartych PR, czekają na test właściciela: `capture_state_manager.cpp` (#199), `replay_controller.cpp` (#200),
   `audio_manager.cpp` (#201).
2. `game_profile_manager.cpp` (6,01), `update_manager.cpp` (6,76), `recording_profile.cpp` (6,95).
3. `plugin_main.cpp`: `setup_playtape_ui` (116 linii).
4. Pozostałe pliki z audytu (131), wydajność, bezpieczeństwo, końcowy audyt i wpływ na alfę.

## Uwaga: CI w GitHub

Jedyny workflow (`playtape-logic.yml`) ma filtr `paths` (`logic/**`, locale, `check-locale.py`). PR, który nie dotyka tych ścieżek (np. #183, #184, #185), nie uruchamia żadnej kontroli: to zamierzone (`AGENTS.md`, „Git and GitHub workflow”; build Windows tylko lokalnie). Bramką jest `agent-check.ps1` GREEN; brak kontroli GitHub nie jest traktowany jako zaliczenie.

**Known tour flake (observed during QA-08g):** one `-TourOffscreen` run showed the replay pill as "Błąd konfiguracji" on the Games page; a re-run of identical code was normal. The replay controller can reach `Error` in the OBS-less tour before the screenshot (timing). Treat one-off differences in header/status text as flake only after re-running.

## Baza (audyt CodeScene 2026-12-11)

`analyze_change_set` względem bazy OBS `65c320b`: uwagi w 131 plikach autorskich (Complex Method 90, Complex
Conditional 72, Large Method 65, Bumpy Road 51) — dług utrzymaniowy, nie lista błędów. Najniższe oceny na starcie:

| Plik | Ocena bazowa |
|---|---|
| `frontend/playtape_workspace.cpp` | 2,15 |
| `frontend/views/settings/recording_page.cpp` | 3,28 |
| `core/clip_index_manager.cpp` | 3,87 |
| `frontend/native_video_player.cpp` | 4,06 |
| `core/capture_state_manager.cpp` | 4,59 |
| `core/replay_controller.cpp` | 4,94 |
| `core/audio_manager.cpp` | 5,17 |
| `frontend/clip_library_widget.cpp` | 5,19 |
| `frontend/clip_editor_widget.cpp` | 5,28 |
| `core/game_catalog.cpp` | 5,41 (→ 8,15, QA-05) |
| `core/hotkey_manager.cpp` | 5,80 (→ 7,61, QA-03) |
| `core/game_profile_manager.cpp` | 6,01 |
| `core/update_manager.cpp` | 6,76 |
| `core/recording_profile.cpp` | 6,95 |
| `core/lol_api_provider.cpp` | 7,91 |
| `frontend/obs_frontend_gateway.cpp` | 7,97 (`event_to_string` to płaska tabela, zostawiona) |

Świadomie nieruszone: duże funkcje testowe (bramka pilnuje, żeby nie rosły; nowe przypadki idą do osobnych funkcji).
