# PlayTape — Stan projektu (STATUS)

> Aktualizuj ten plik po każdym zakończonym zadaniu. To pierwszy dokument, który
> czyta nowy agent lub człowiek wracający do projektu.

**Ostatnia aktualizacja:** 2026-11-27
**Wersja:** `0.18.2-m5f` (commit `9c60807`, 2026-11-14)
**Baza OBS:** `33.0.1` (`65c320b`)
**Repo:** https://github.com/9Erza/PlayTape (prywatne), gałąź `main`

## W skrócie

PlayTape to fork OBS Studio z własnym interfejsem (Qt 6) i całą logiką w pluginie
`plugins/playtape-core`. Etapy M1–M5F są zrobione: wykrywanie gier, automatyczny
replay buffer, profile gier, kompozytor scen, mikser audio, biblioteka i edytor
klipów, tray/autostart, diagnostyka, smart clips (CS2 GSI, LoL API), redesign UI,
instalator (Inno Setup) i paczka portable. `test-playtape-core.exe`: 100% PASS
(stan z M5-F).

## Co jest zweryfikowane, a co nie

| Obszar | Stan |
|---|---|
| Testy jednostkowe `test-playtape-core` (14–15 pakietów) | PASS (M5-F, 2026-11-14) |
| Paczka portable + instalator (`verify-package.ps1`) | PASS (M5-F) |
| Nagrywanie/replay w CS2 przez właściciela | Testowane ręcznie; M5-F naprawił błędy z tych testów (4:3 stretched, układ zakładki Gry). Ponowny test po M5-F: **NIE ZROBIONY** |
| Wpływ na FPS / frametime w grze (1% low) | **NOT TESTED** (M5-B) |
| Zużycie zasobów w idle / tray | Zmierzone w M5-B (ok. 210–230 MB RAM) |
| Inne gry niż CS2 / LoL | **NOT TESTED** |
| Aktualizacje OBS upstream (po 33.0.1) | Nie robione |
| GitHub Actions / CI | Brak (workflowy OBS celowo usunięte 2026-11-27) |

## Znane otwarte sprawy

- Repo dopiero trafiło na GitHuba (2026-11-27); wcześniej istniało tylko lokalnie.
- Wcześniejsza wersja WinUI 3 (osobna architektura) została porzucona i usunięta
  z GitHuba. Nie wracać do niej.
- Licencja: docelowo GPL (patrz `LICENSING.md`), ale repo jest prywatne. Przed
  publiczną dystrybucją binarek trzeba udostępnić źródła (wymóg GPL).
- Brak automatycznego CI: buildy i testy uruchamia się lokalnie na Windows.

## Historia wersji

| Wersja | Data | Etap | Raport |
|---|---|---|---|
| 0.18.2 | 2026-11-14 | M5-F: profile przechwytywania per gra, 4:3 stretched, responsywny UI Gier | `M5F_CAPTURE_AND_LAYOUT_FIXES.md` |
| 0.18.1 | 2026-11-14 | M5-E: start bez safe mode, auto-fit Studio, domyślne ustawienia ekranu | `M5E_CRITICAL_RUNTIME_FIXES.md` |
| 0.18.0 | 2026-11-14 | M5-D: głęboki audyt kodu | `M5D_DEEP_CODE_AUDIT.md` |
| 0.17.x | 2026-11-14 | M5-A–C: domknięcie produktu, stabilność, Windows shell, multi-monitor | `M5A_*`, `M5B_*`, `M5C_*` |
| 0.15–0.16 | 2026-11-13/14 | M4-E–F: silnik nagrywania, profile kodowania, redesign UI | `M4E_*`, `M4F*_*` |
| 0.10–0.14 | 2026-11-13 | M3-F–M4-D: instalator, diagnostyka, aktualizacje, smart clips | `M3F_*`, `M4A_*`–`M4D_*` |
| < 0.10 | 2026-11-11/12 | M0–M3-E: fundament, wykrywanie gier, replay, workspace, audio, klipy, tray | `M1A_*`–`M3E_*` |

(Daty i wersje odtworzone z historii gita i nazw paczek w `dist/`.)
