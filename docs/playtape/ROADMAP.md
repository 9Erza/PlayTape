# PlayTape — Roadmapa

> Aktualizacja: 2026-12-10 (plan UI; plan 2026-12 w archiwum). Pierwotnie po audycie [`AUDIT_2026-11-27.md`](AUDIT_2026-11-27.md).
> Szczegóły każdego zadania (pliki, kroki, kryteria akceptacji): [`BACKLOG.md`](BACKLOG.md).
>
> **Cel produktu:** lekka alternatywa dla ShadowPlay/Medal na Windows 11 — replay buffer
> startujący sam z grą, zapis klipu jednym skrótem, biblioteka i szybkie przycinanie/udostępnianie,
> bez kont, chmury i telemetrii, z zerowym narzutem w idle. Darmowy rdzeń, ewentualne Premium
> później jako usługi (patrz M11).

## Plan UI 2026-12 (priorytet: przyjemny, dopracowany interfejs)

Kierunek właściciela (2026-12-10): teraz dopracowanie interfejsu; Smart Clips nie są używane ani testowane.
Karty i zasady projektu: [`BACKLOG.md`](BACKLOG.md) → „Plan UI 2026-12”. Poprzedni plan (wszystko ✅/🧪):
[`archive/ROADMAP_2026-12.md`](archive/ROADMAP_2026-12.md).
**Sprawdzanie:** każda zmiana UI przez `agent-check.ps1 -TourOffscreen` i obejrzenie `scratch\ui-tour\*.png` (1280×720 i
1920×1080). Właściciel może grać: bez okien, bez `-Tour`. Czego tour nie pokazuje → PR z **UI NOT VERIFIED**, bez scalania.

| # | Stan | ID | Zadanie | Prio | Rozm. | Gdzie | Zależy od |
|---|---|---|---|---|---|---|---|
| 1 | ✅ [#170](https://github.com/9Erza/PlayTape/pull/170) | UI-02 | Tour z przykładowymi danymi (klipy z miniaturami, działający bufor, wykryta gra) + galeria `index.html` | P0 | M | Windows | — |
| 2 | 🧪 [#171](https://github.com/9Erza/PlayTape/pull/171) | UX-28 | Ustawienia pokazują „najlepszy dostępny” enkoder zamiast używanego (strona główna: x264, ustawienia: AMF) | P1 | S | Windows | — |
| — | 🧪 [#173](https://github.com/9Erza/PlayTape/pull/173) | UX-29 | Ucięte przyciski na stronie głównej przy 1280×720 w stanie „bufor działa” | P1 | S | Windows | — |
| 3 | ✅ | UI-03a | Tokeny projektu w `playtape.qss` + skrypt liczący style inline i kolory (zapadka jak `check-ui-literals`) | P0 | M | Windows | UI-02 |
| 4 | 🧪 [#172](https://github.com/9Erza/PlayTape/pull/172) | UI-04 | Smart Clips jako funkcja eksperymentalna: widoczne, wyszarzone, włączane w ustawieniach z ostrzeżeniem (DEC-9) | P1 | S | Windows | — |
| 5 | ⬜ | UI-05 | Strona główna: żywy stan bufora, ostatni klip z miniaturą, chipy zamiast tekstu, układ na 1920×1080 | P1 | M | Windows | UI-03a |
| 6 | ⬜ | UI-06 | Biblioteka: duże miniatury, grupy „Dziś/Wczoraj”, pasek akcji tylko przy zaznaczaniu, prostsze filtry | P1 | L | Windows | UI-02, UI-03a |
| 7 | ⬜ | UI-07 | Odtwarzacz i edytor: skróty klawiszowe, pasek miniatur na osi, gotowe presety eksportu, pusty stan z ostatnimi klipami | P1 | L | Windows | UI-06 |
| 8 | ⬜ | UI-08 | Ustawienia: polskie nagłówki (bez Title Case), sekcje „Zaawansowane”, pasek Zastosuj tylko przy zmianach | P2 | M | Windows | UI-03a |
| 9 | ⬜ | UI-09 | Studio: jeden placeholder podglądu, mikser bez pustej przestrzeni, uporządkowany pasek profilu | P2 | M | Windows | UI-03a |
| 10 | ⬜ | UI-10 | Jeden zestaw ikon SVG (zamiast glifów Unicode), kolor z motywu | P2 | M | Windows | UI-03a |
| 11 | ⬜ | UI-11 | Ruch: przejścia stron, stany hover/pressed, licznik bufora; „ogranicz animacje” z Windows; zero animacji w tle | P2 | M | Windows | UI-05 |
| 12 | ⬜ | UI-12 | Kreator pierwszego uruchomienia: ilustracje kroków, kropki postępu, krok „sprawdź skrót teraz” | P3 | S | Windows | UI-10 |
| 13 | ⬜ | UI-13 | Skala i dostępność: tour w 125/150% DPI, min. 12 px, kontrast AA, widoczny fokus i kolejność Tab | P2 | M | Windows | UI-03a |
| 14 | ⬜ | UI-14 | Powiadomienie po zapisie klipu: miniatura + „Otwórz / Przytnij”, spójne z resztą UI | P3 | S | Windows | UI-10 |
| 15 | ⬜ | UI-15 | Windows 11: tło Mica w pasku bocznym i oknach dialogowych (z wyłączeniem przy przezroczystości off) | P3 | S | Windows | UI-03a |

Kolejność ma sens: najpierw **widzieć** (UI-02) i **mieć jeden styl** (UI-03a), potem ekrany od najczęściej
używanych (strona główna, biblioteka, edytor), na końcu szlif (ikony, ruch, kreator).

## Otwarte z wcześniejszych etapów

Zamknięte etapy M6–M12, „Przebudowa produktu” i „Po przebudowie” są w
[`archive/ROADMAP_2026-11.md`](archive/ROADMAP_2026-11.md) (pełne tabele z PR). Wszystkie ich pozycje 🧪
właściciel zaakceptował 2026-11-29; testy w grze zbiera [`MANUAL_TEST_CHECKLIST.md`](MANUAL_TEST_CHECKLIST.md).
Otwarte zostały tylko te pozycje:

| Stan | ID | Zadanie | Prio | Rozm. | Zależy od |
|---|---|---|---|---|---|
| ✅ [#182](https://github.com/9Erza/PlayTape/pull/182) | QA-06 | Eksport diagnostyki niezależny od odziedziczonego `PSModulePath` | P2 | S | Windows |
| ⬜ | QA-07 | Rozbić `CaptureStateManager::tick` i `handle_frontend_event` (najpierw testy) | P3 | M | test w grze |
| ⬜ | QA-08 | Code Health widoków (QA-08a ✅ `initialize`): workspace, Nagrywanie, odtwarzacz; razem z kartami UI | P3 | L | UI-03a |
| ⬜ 👤 | M6-T | Świeży build z czystego klonu + test ręczny wg `MANUAL_TEST_CHECKLIST.md` | — | — | — |
| ⬜ 👤 | P-01 | Pomiar wpływu na FPS w CS2 (`scripts/measure-fps.ps1`), dziś **NOT TESTED** | P1 | — | — |
| ⬜ 👤 | UX-23 | Pełna ścieżka od gry do klipu i pomiary w prawdziwym środowisku | P1 | M | — |
| ⬜ | UX-24 | Paczki i podstrona po odbiorze UI | P2 | M | UX-23 |
| ⬜ | WIN-02 | Odbiór startu okna, zasobnika i przejścia do Classic (kod jest; zostaje test) | P1 | S | — |
| ⬜ ❓ | B-01 | Wariant „slim” ([inwentaryzacja](B01_SLIM_INVENTORY.md)); CEF zostaje | P2 | M | DEC-3 |
| ⬜ | REL-01 | Źródła GPL: repo publiczne ✅ (2026-12-11); otwarte źródła gotowych zależności i link obok instalatora | P1 | — | — |
| ⬜ | REL-17 | Kandydat 0.20.0-alpha.1: instalator, portable, źródła i SHA-256 z jednego commita (dokumenty gotowe; czeka na Inno Setup 6) | P1 | zgoda właściciela | Windows |
| ⬜ 👤 | REL-02 | Podpis kodu (certyfikat) | P1 | — | — |
| ⬜ ❓ | M11 | Premium jako usługi (tylko po M10), karty w `BACKLOG.md` | P3 | — | DEC-7 |

Wydanie `0.20.0-alpha.1`: [plan i bramy](INITIAL_RELEASE_PLAN.md), [materiały](ALPHA_RELEASE_MATERIALS.md).

## Jak agent wybiera zadanie

1. Jeśli właściciel wskazał zadanie, rób to wskazane.
2. Inaczej: pierwszy wiersz ⬜ z bieżącej tabeli „Plan …” (dziś „Plan UI 2026-12”), którego zależności są ✅/🧪 i którego kolumna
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
