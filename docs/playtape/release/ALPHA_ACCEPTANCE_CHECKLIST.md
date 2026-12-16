# PlayTape 0.20.0-alpha.2 - odbiór w 15 minut

Dla właściciela, kiedy zdecyduje się testować. Do tego czasu wszystko poniżej: **NOT TESTED**.
Gra nie jest potrzebna. Plan i wcześniejsze dowody: [RELEASE.md](RELEASE.md).

**Znane przed odbiorem:** instalator i `PlayTape.exe` są **niepodpisane** (REL-02), SmartScreen może ostrzec.
## Pliki

Jeden plik z [wydania](https://github.com/9Erza/PlayTape/releases/tag/v0.20.0-alpha.2): `PlayTape-Setup-0.20.0-alpha.2-win-x64.exe`.
Suma SHA-256 jest w opisie wydania.

## Kroki

| # | Min | Co zrobić | Oczekiwane | Wynik |
|---|---|---|---|---|
| 1 | 1 | `Get-FileHash <pobrany plik>.exe` i porównaj z sumą w opisie wydania | Suma zgodna | |
| 2 | 2 | Uruchom instalator (starszą alfę zaktualizuje w miejscu), potem PlayTape z menu Start | Wersja `0.20.0-alpha.2`, okno startuje bez błędów | |
| 3 | 2 | Przejdź kreator (przy nowej konfiguracji): folder `Filmy\PlayTape test ąćęł`, jakość **Lekka**, enkoder zalecany. Zamknij i uruchom ponownie | Ustawienia zostały | |
| 4 | 3 | Studio → **+ Ekran**. Włącz bufor, odczekaj 30 s, zapisz powtórkę skrótem z nagłówka. Nagraj też 10 s ręcznie | Oba pliki w **Klipach**, jest obraz i dźwięk | |
| 5 | 3 | Przytnij klip, wyeksportuj **10 MB** i **50 MB**, otwórz oba poza PlayTape | Najwyżej 10 000 000 B i 50 000 000 B, oryginał nietknięty | |
| 6 | 1 | Przeciągnij, zmaksymalizuj, zamknij do zasobnika i przywróć okno | Działa, pasek zadań dostępny | |
| 7 | 1 | Ustawienia → Smart Clips | Oznaczone jako eksperymentalne i wyłączone; włączenie wymaga zgody w oknie z ostrzeżeniem | |
| 8 | 2 | Odinstaluj przez Ustawienia Windows → Aplikacje | Aplikacja i skróty znikają, nagrania zostają | |

**Przy FAIL:** podaj numer kroku, `winver`, GPU i log (Ustawienia → Diagnostyka → „Otwórz katalog logów”).

## Poza tymi 15 minutami (otwarte bramy)

| Brama | Stan |
|---|---|
| Nagranie i powtórka w prawdziwej grze | **NOT TESTED** |
| Podpis kodu | **niepodpisane** |
| Źródła zależności | linki w opisie wydania (`RELEASE.md` §3) |
| Czysty Windows 11, GPU Intel/NVIDIA, współistnienie z OBS | **NOT TESTED** |
| Pobranie wydania bez logowania | **NOT TESTED** (wydania nie ma) |
