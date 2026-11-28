# PlayTape — Strategia Synchronizacji z Upstream (Upstream Strategy)

## 1. Baza i Repozytoria

PlayTape jest forkiem oficjalnego projektu **OBS Studio** (`obsproject/obs-studio`).
Aby zachować pełną stabilność i możliwość łatwej aktualizacji silnika, przyjęto ścisłe zasady zarządzania gałęziami i śledzenia zmian z upstreamu.

### Informacje o bazie M0:
- **Oficjalne źródło**: `https://github.com/obsproject/obs-studio.git`
- **Nazwa zdalnego repozytorium upstream**: `upstream`
- **Wersja bazowa (Tag)**: `33.0.1`
- **Commit bazowy**: `65c320b46e1af5c7a555161aea6182cdf7a8c524`
- **Gałąź deweloperska PlayTape**: `main`

---

## 2. Architektura Minimalnego Działania (Minimal Surface Diff)

Podstawową przyczyną problemów z utrzymaniem forków oprogramowania open-source jest rozległe, rozproszone modyfikowanie kodu rdzennego projektu. PlayTape stosuje zasadę **Minimalnego Rozproszenia Zmian**:

1. **Bezwzględna ochrona `libobs`**:
   - Rdzenny silnik `libobs` oraz `deps/` nie są bezpośrednio modyfikowane.
   - Wszelkie rozszerzenia API realizowane są poprzez oficjalne mechanizmy wtyczek (`obs_register_source`, `obs_register_output`, `obs_frontend_add_event_callback`).
2. **Modularność funkcji PlayTape**:
   - Funkcjonalności takie jak automatyczna detekcja gier, zarządzanie klipami czy inteligentny kontroler bufora są implementowane jako niezależne moduły OBS w katalogu `plugins/` lub dedykowane biblioteki pomocnicze.
3. **Izolacja warstwy UI**:
   - Nowy interfejs PlayTape jest organizowany w dedykowanych komponentach / widokach, zastępując lub osadzając się ponad natywnym oknem głównym OBS, z minimalną ingerencją w istniejące pliki `OBSBasic.cpp` / `OBSApp.cpp`.

---

## 3. Procedura Aktualizacji Silnika (Upstream Tracking)

W momencie wydania nowej stabilnej wersji OBS Studio (np. `33.1.0` lub `34.0.0`), procedura aktualizacji przebiega wg poniższego schematu:

```
[ upstream/33.0.1 ] ───────────────────────────> [ upstream/33.1.0 ]
         │                                               │
         ▼ (Fork baseline)                               │
   [ PlayTape M0 ]                                       │
         │                                               │
         ▼ (PlayTape Commits / Plugins / Custom UI)      │
   [ PlayTape main ] ◄───────── (Git Merge / Rebase) ────┘
```

### Instrukcja krok po kroku:
1. **Pobranie nowych tagów i gałęzi z upstreamu**:
   ```powershell
   git fetch upstream --tags
   ```
2. **Utworzenie tymczasowej gałęzi integracyjnej**:
   ```powershell
   git checkout -b chore/upstream-sync-33.1.0 main
   ```
3. **Integracja zmian (Merge z zachowaniem historii)**:
   ```powershell
   git merge 33.1.0
   ```
4. **Weryfikacja konfliktów**:
   - Ze względu na brak modyfikacji w `libobs`, konflikty będą ograniczone wyłącznie do potencjalnych zmian w CMakePresets lub punktach wejścia frontendu.
5. **Aktualizacja submodułów**:
   ```powershell
   git submodule sync --recursive
   git submodule update --init --recursive
   ```
6. **Weryfikacja testowa (Preset build & Portable launch)**:
   - Przeprowadzenie pełnego audytu kompilacji oraz testowego uruchomienia w trybie portable.
7. **Zatwierdzenie i włączenie do gałęzi `main`**.

---

## 4. Polityka Kontrybucji do Upstreamu (Upstreaming Fixes)

Jeżeli w trakcie rozwoju PlayTape zostaną wykryte:
- Błędy w silniku `libobs`,
- Problemy z hakami graficznymi na specyficznych konfiguracjach Windows 11 / GPU,
- Błędy w enkoderach sprzętowych lub protokołach wyjściowych,

Poprawki te będą przygotowywane jako czyste, niezależne patche i zgłaszane w postaci Pull Requestów bezpośrednio do repozytorium `obsproject/obs-studio`. PlayTape wspiera rozwój ekosystemu OBS i nie traktuje poprawek silnikowych jako własności zastrzeżonej.

## Pliki upstream celowo usunięte (CL-02, 2026-11-28)

Przy synchronizacji z OBS te ścieżki zostają usunięte (konflikt „modify/delete” rozwiązuj `git rm`):
`.github/actions/`, `.github/scripts/`, `.github/FUNDING.yml`, `.cirrus.yml` (CI OBS — workflowy usunięte wcześniej,
PlayTape używa tylko `.github/workflows/playtape-logic.yml`), `COC.rst`, `COMMITMENT`, `CONTRIBUTING.md`, `SECURITY.md`
(zasady projektu OBS, nie dotyczą PlayTape). `COPYING`, `AUTHORS` i `README.rst` (oryginalne readme OBS) zostają.
