# Postęp refaktoryzacji CodeHealth (etap II, od 2026-12-11)

Dokument roboczy: pozwala wznowić pracę po kompakcji kontekstu. Raport audytu i bazowe oceny:
[`AUDIT_2026-12-11_CODEHEALTH.md`](AUDIT_2026-12-11_CODEHEALTH.md). Zasady: `AGENTS.md` → „Code Health”.
Zakres: tylko kod autorski PlayTape, nie upstream OBS. Ocena = `code_health_score` (CodeScene MCP, lokalnie), nie ocena całego repo.

## Zrobione

| ID | PR | Pliki | Code Health przed → po | Co usunięto | Weryfikacja |
|---|---|---|---|---|---|
| UI-03a | (ten PR) | `audio_mixer_card.cpp`, `theme/playtape.qss`, `pt_style.hpp`, `scripts/check-ui-styles.py` | 7,81 → 7,92 | 43 style inline → klasy QSS, `set_pt_class`, zapadka stylów w `agent-check` | `agent-check -TourOffscreen` GREEN, zrzuty miksera bez różnic |

## Do zrobienia (kolejność)

1. QA-08 `playtape_workspace.cpp` (2,15), potem `recording_page.cpp` (3,28), `native_video_player.cpp` (4,06), biblioteka, edytor.
2. `clip_index_manager.cpp` (4,44).
3. QA-07 `capture_state_manager.cpp` (4,59), `replay_controller.cpp` (4,94): najpierw testy decyzji w `logic/`.
4. `audio_manager.cpp`, `game_profile_manager.cpp`, `update_manager.cpp`, `recording_profile.cpp`.
5. Pozostałe pliki z audytu (131), wydajność, bezpieczeństwo, końcowy audyt i wpływ na alfę.

## Następny krok

Zobacz pierwszy wiersz „Do zrobienia”.
