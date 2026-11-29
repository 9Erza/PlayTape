# QA-01 — macierz okna i dostępności (raport automatyczny)

Data: 2026-11-28 · PR: [#103](https://github.com/9Erza/PlayTape/pull/103)

Cel karty: sprawdzić normalne okno, maksymalizację, przywracanie, Snap, przeciąganie
pustym nagłówkiem, podwójne kliknięcie, zasobnik, powrót do Classic oraz kluczowe
skróty (Alt+Spacja, Alt+F4, Tab) na dostępnym sprzęcie.

## Środowisko przebiegu

- Windows 11 x64, pulpit 1920×1080, skalowanie systemowe **100%** (`AppliedDPI=96`).
- Obszar roboczy: `0,0 1920×1032` (pasek zadań 48 px na dole).
- `PlayTape.exe --portable --multi --ui-tour` (build RelWithDebInfo, `main` po UX-27).
- `scripts\agent-check.ps1 -Tour`: **GREEN** (build, testy, logika, locale, 36 PNG).

## Wynik automatyczny

| Obszar | Wynik | Dowód |
|---|---|---|
| Maksymalizacja mieści się w obszarze roboczym | **PASS** | `window_geometry.txt`: `result=PASS`, `maximized_client=0,23 1920×1009` |
| Przywrócenie poprzedniej geometrii | **PASS** | `restored=yes`, `result=PASS` |
| Widoki Gry / Klipy / Studio / Ustawienia / Edytor przy 1280×720 | **PASS** | 36 zrzutów w `scratch\ui-tour\` |
| Te same widoki przy 1920×1080 | **PASS** | 36 zrzutów, bez poziomego przycięcia |
| Stopka projektu i menu linków | **PASS** | `project_footer.png`, `menu_project_links.png` |
| Fokus klawiatury w formularzach ustawień | **PASS** | test `QA-01` w `test_core_foundation.cpp`: każdy przycisk/pole/suwak ma politykę fokusu inną niż `NoFocus` |
| Motyw, brak nieznanych tokenów QSS | **PASS** | test motywu w `test_core_foundation.cpp` |
| Kolor natywnego paska tytułu | **NOT TESTED** wizualnie | Zrzut Qt obejmuje obszar klienta. WIN-01 ustawia kolor przez DWM. |

## Kontynuacja po STUDIO-01 i UX-15

- Tura bazowa po PR #105 zawiera **38 PNG** w 1280×720 i 1920×1080, w tym Studio.
- Tura UX-03 w PR #107 zawiera **40 PNG**, w tym stan niezapisanych zmian w Nagrywaniu w obu rozmiarach.
- Tura UX-14b w PR #108 zawiera **43 PNG**, w tym trzy okna scen Studio (`dialog_scene_*.png`).
- Tura UX-14d w PR #110 zawiera **45 PNG**, w tym syntetyczny błąd startu bufora w obu rozmiarach.
- Tura UX-14e w PR #111 zawiera **47 PNG**, w tym rzeczywiste okna Właściwości i Filtry
  (`dialog_source_properties.png` i `dialog_source_filters.png`).
- Tura STUDIO-02 w PR #113 zawiera **48 PNG**, w tym menu `menu_studio_scenes.png`.
  Osobny przebieg `QT_SCALE_FACTOR=1.25` pokazuje przyciski i menu także w obszarze
  roboczym przy symulowanym skalowaniu Qt. Test headless obejmuje Tab, Spację i ochronę ostatniej sceny.
- Tura STUDIO-03 w PR #114 zawiera **52 PNG**, w tym oba stany blokady prywatnego
  źródła testowego. Układ sprawdzono w PL i EN przy 1280×720 oraz przy `QT_SCALE_FACTOR=1.25`.
- Tura ze skalowaniem używa rzeczywistego dostępnego widoku zmaksymalizowanego okna. Sam stan „maksymalizowane” jest niewystarczający. Kontrola wymaga dopasowania klienta do obu boków i dolnej krawędzi obszaru roboczego oraz przywrócenia wcześniejszego położenia i rozmiaru.
- Testy klawiatury wysyłają zdarzenia Qt do własnych widgetów w środowisku headless. Sprawdzają pełne przejście Tab przez widoczne i aktywne elementy czterech formularzy ustawień, kolejność GitHub → wsparcie → menu, Enter w kreatorze, dialogu braku źródeł i dialogu Kosza oraz Esc w kreatorze.

| Skala Qt | Obszar roboczy logiczny | Klient po maksymalizacji | Przywrócenie |
|---|---|---|---|
| 100% | 1920×1032 | 0,23 1920×1009 | PASS |
| 125% | 1536×826 | 0,18 1536×807 | PASS |
| 150% | 1280×688 | 0,15 1280×673 | PASS |
| 200% | 960×516 | 0,12 960×505 | PASS |

Skalowanie 125–200% było ustawione przez zmienną QT_SCALE_FACTOR dla poszczególnych procesów, na pojedynczym ekranie. Przy 200% pasek sterowania odtwarzaniem przechodzi do dwóch wierszy, a przycisk eksportu zostaje w stopce obok przewijalnych opcji.

## Czego automaty nie zastąpią — NOT TESTED (właściciel)

Poniższe wymagają fizycznej myszy, wielu monitorów lub zmiany skalowania systemu.
Nie były uruchamiane i nie są oznaczone jako zaliczone:

- Snap (przeciągnięcie do krawędzi/rogu), przyciąganie do połowy ekranu.
- Przeciąganie okna za pusty fragment nagłówka i podwójne kliknięcie nagłówka.
- Alt+Spacja (menu systemowe) i Alt+F4 (zamknięcie do zasobnika).
- Minimalizacja do zasobnika, przywrócenie z zasobnika, powrót z Classic do PlayTape.
- Skalowanie 125% i 150% na tym samym i na drugim monitorze.
- Monitor po lewej stronie (ujemne współrzędne), pasek zadań z autoukrywaniem.
- Przejście Tab przez całe okno, od nawigacji PlayTape przez formularz do stopki, oraz kontrast fokusu w fizycznym trybie wysokiego kontrastu.

## Następny krok właściciela

Wykonać punkty z `MANUAL_TEST_CHECKLIST.md` → sekcja `QA-01`, zanotować wynik i
skalowanie monitora. Dopiero wtedy QA-01 można oznaczyć jako ✅.
