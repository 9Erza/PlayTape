# PlayTape 0.20.0-alpha.1 - odbiór w 15 minut

Dla właściciela, kiedy zdecyduje się testować. Do tego czasu wszystko poniżej: **NOT TESTED**.
Gra nie jest potrzebna. Plan i wcześniejsze dowody: [RELEASE.md](RELEASE.md).

**Znane przed odbiorem:** instalator i `PlayTape.exe` są **niepodpisane** (REL-02), SmartScreen może ostrzec.
Źródła gotowych zależności nie są jeszcze kompletne ([DEPENDENCY_SOURCES.md](DEPENDENCY_SOURCES.md)).
Pełny `verify-package.ps1` (cicha instalacja i deinstalacja) nie był uruchamiany; tylko `-NoInstall`.

## Pliki

Wszystkie leżą w `dist\`. Commit kandydata podaje `PlayTape-0.20.0-alpha.1-SOURCE_MANIFEST.md`.

| Plik | Suma SHA-256 w |
|---|---|
| `PlayTape-Setup-0.20.0-alpha.1-win-x64.exe` | `SHA256SUMS-0.20.0-alpha.1.txt` (wydanie) i `SHA256SUMS-0.20.0-alpha.1-packages.txt` (lokalnie) |
| `PlayTape-0.20.0-alpha.1-win-x64-portable.zip` | jak instalator |
| `PlayTape-0.20.0-alpha.1-sources.zip` | `SHA256SUMS-0.20.0-alpha.1.txt` |

## Kroki

| # | Min | Co zrobić | Oczekiwane | Wynik |
|---|---|---|---|---|
| 1 | 1 | `Get-FileHash .\dist\PlayTape-*.exe, .\dist\PlayTape-*.zip` i porównaj z plikami sum | Sumy zgodne | |
| 2 | 2 | Uruchom instalator (starszą alfę zaktualizuje w miejscu), potem PlayTape z menu Start | Wersja `0.20.0-alpha.1`, okno startuje bez błędów | |
| 3 | 2 | Przejdź kreator (przy nowej konfiguracji): folder `Filmy\PlayTape test ąćęł`, jakość **Lekka**, enkoder zalecany. Zamknij i uruchom ponownie | Ustawienia zostały | |
| 4 | 3 | Studio → **+ Ekran**. Włącz bufor, odczekaj 30 s, zapisz powtórkę skrótem z nagłówka. Nagraj też 10 s ręcznie | Oba pliki w **Klipach**, jest obraz i dźwięk | |
| 5 | 3 | Przytnij klip, wyeksportuj **10 MB** i **50 MB**, otwórz oba poza PlayTape | Najwyżej 10 000 000 B i 50 000 000 B, oryginał nietknięty | |
| 6 | 1 | Przeciągnij, zmaksymalizuj, zamknij do zasobnika i przywróć okno | Działa, pasek zadań dostępny | |
| 7 | 1 | Ustawienia → Smart Clips | Oznaczone jako eksperymentalne i wyłączone; włączenie wymaga zgody w oknie z ostrzeżeniem | |
| 8 | 2 | Odinstaluj przez Ustawienia Windows → Aplikacje | Aplikacja i skróty znikają, nagrania zostają | |

Wersję portable można sprawdzić bez instalacji: rozpakuj ZIP do pustego folderu i uruchom `PlayTape.bat`
(ustawienia zostają w tym folderze).

**Przy FAIL:** podaj numer kroku, `winver`, GPU i log (Ustawienia → Diagnostyka → „Otwórz katalog logów”).

## Poza tymi 15 minutami (otwarte bramy)

| Brama | Stan |
|---|---|
| Nagranie i powtórka w prawdziwej grze | **NOT TESTED** |
| Podpis kodu | **niepodpisane** |
| Źródła gotowych zależności obok instalatora | w wydaniu (REL-01, `fetch-dependency-sources.ps1`) |
| Czysty Windows 11, GPU Intel/NVIDIA, współistnienie z OBS | **NOT TESTED** |
| Pobranie wydania bez logowania | **NOT TESTED** (wydania nie ma) |
