# Pierwsze wydanie PlayTape

**Proponowana wersja** `0.20.0-alpha.1` · Windows 11 x64 · GitHub Prerelease

**Audyt** 2026-11-29 · baza `104463019` · obecna wersja robocza `0.19.0-m12`

## Co dostaje użytkownik

- Jeden instalator `PlayTape-Setup-0.20.0-alpha.1-win-x64.exe`. Standardowa instalacja dla bieżącego użytkownika, skrót w menu Start i deinstalacja z Ustawień Windows. Paczka dla użytkownika nie zawiera wariantu portable.
- Pierwszy start prowadzi do wyboru folderu nagrań, jakości i długości bufora. Po ukończeniu konfiguracji ekran Przechwytywanie pokazuje stan źródła, bufora i właściwy skrót.
- Ścieżka odbiorowa to ręczne nagranie albo powtórka z dźwiękiem, znalezienie klipu w bibliotece, przycięcie i zapis osobnego MP4. Profile 10 MB i 50 MB należą do obietnicy wydania po potwierdzeniu limitów na rzeczywistym pliku wynikowym.
- Alpha ogranicza wsparcie do sprawdzonych konfiguracji. Po usunięciu najważniejszych problemów z pierwszych instalacji i uzyskaniu wyników z kilku konfiguracji można przejść do `0.20.0-beta.1`.

## Plan od obecnego stanu do instalatora

| Kolejność | Zadanie | Kryterium odbioru |
| --- | --- | --- |
| 1 | **REL-09 · Ścieżka instalatora** | Pełna wersja jest spójna w `PlayTape.exe`, instalatorze, nazwie i tagu. Skrypt wydania tworzy EXE, jego SHA-256 i notatki. Staging zawiera FFmpeg, ffprobe, backend TLS Qt, wymagane DLL i licencje. |
| 2 | **REL-10 · Czysty Windows i dane** | Windows 11 x64, zwykłe konto, bez OBS, narzędzi builda i FFmpeg w PATH. Zainstaluj, uruchom z menu Start, przejdź kreator w PL/EN. Sprawdź folder z polskimi znakami, ponowny start, zasobnik, autostart opt-in, zmianę rozmiaru okna, aktualizację z poprzedniego builda testowego i deinstalację. Nagrania i potrzebne ustawienia pozostają dostępne. |
| 3 | **REL-11 · Pierwszy udany klip** | W odizolowanym środowisku wykonaj pełny test od źródła kontrolnego do eksportu, w tym dźwięk systemowy/mikrofon, plik odtwarzalny poza PlayTape, eksport 10/50 MB, anulowanie, brak miejsca i niedostępne źródło. Właściciel lub tester potwierdza nagranie i powtórkę na co najmniej jednej grze oraz użyteczność obsługi na drugim sprzęcie lub enkoderze. Test gry nie wymaga CS2. |
| 4 | **REL-12 · Granice integracji i deinstalacji** | Instalator i deinstalator działają w granicach PlayTape. Wycofać automatyczny dostęp deinstalatora do katalogów Steam/CS2. Dla integracji GSI ustalić jawne, odrębne włączenie i usunięcie z aplikacji. W wydaniu nie obiecywać zgodności z anti-cheatem bez potwierdzenia. |
| 5 | **REL-01 / REL-02 · Źródła i tożsamość wydawcy** | Uzgodnić publiczne udostępnienie odpowiadających źródeł i wymaganych komponentów z tego samego wydania. Sprawdzić historię przed zmianą widoczności lub przygotować osobny publiczny punkt pobrania. Domknąć noty/licencje zależności. Podpisać końcowe EXE aplikacji i instalatora, dodać znacznik czasu i sprawdzić pobraną kopię na czystym Windowsie. |
| 6 | **REL-13 · Publikacja i aktualizacje alpha** | Wyjaśnić zachowanie sprawdzania aktualizacji dla kanału alpha. Udostępnić bezpośrednie odnośniki do wersji, instalatora i źródeł, krótką instrukcję PL/EN, znane ograniczenia i sposób zgłoszenia błędu. Po udanym pilotażu właściciel zatwierdza publiczną publikację. |

REL-10, REL-11 i przegląd licencji można zacząć równolegle. Po zmianie REL-12
powtórz odbiór instalatora i deinstalatora. Podpis należy zweryfikować na
ostatecznych plikach przed wyliczeniem SHA-256. Sprawdź pobranie z docelowego
linku i dostęp do źródeł w sesji bez logowania.

## Konkretne wyniki audytu

- Skrypt wydania porównywał samą wersję liczbową i publikował ZIP portable. Staging instalatora zawierał README z instrukcją portable. REL-09 oddziela oba scenariusze i wymaga pełnej wersji aplikacji, włącznie z sufiksem.
- Weryfikator instalatora sprawdzał obecność FFmpeg, ale pomijał ffprobe oraz zgodność metadanych `PlayTape.exe`. Brak ffprobe mógłby ujawnić się dopiero przy indeksowaniu biblioteki. REL-09 egzekwuje oba pliki, pełną wersję i brak plików portable.
- Kreator oznacza pierwszy start jako ukończony przed zastosowaniem ustawień. `set_output_folder()` ignoruje wynik tworzenia folderu i zapisu profilu. REL-10 ma odrzucać niedostępny katalog, zachować ostatnią działającą lokalizację i pozwolić poprawić wybór w kreatorze.
- Presety 10/50 MB planują bitrate, a końcowa ścieżka eksportu uznaje sukces po zapisaniu niepustego pliku. REL-11 ma sprawdzić rzeczywistą liczbę bajtów przed zgłoszeniem sukcesu i dać możliwość skrócenia klipu albo ponowienia eksportu.
- Skrypt instalatora ma kod usuwania `gamestate_integration_playtape.cfg` poza katalogiem PlayTape. Smart Clips są domyślnie wyłączone, ale aktywacja Smart Clips może też uruchomić ścieżkę konfiguracji CS2. To wymaga domknięcia REL-12, nawet gdy gra nie jest częścią testu alpha.
- Sprawdzanie aktualizacji używa GitHub `releases/latest`, które pomija prerelease. Dla pierwszej alfy bezpośredni link do konkretnej wersji jest przewidywalny. W aplikacji komunikat nie może sugerować, że alpha jest aktualna tylko dlatego, że API nie znalazło pełnego wydania. [Dokumentacja GitHub](https://docs.github.com/en/rest/releases/releases#get-the-latest-release)
- Repozytorium jest prywatne, a dokumentacja licencji zawiera rozbieżne deklaracje o publicznej dostępności i o wariancie GPL. Przed publikacją binariów potwierdzić zasady dostępu do odpowiadającego kodu i obowiązki dla dokładnych buildów zależności. [Licencja w repozytorium](../../COPYING) · [GNU GPL FAQ](https://www.gnu.org/licenses/gpl-faq.html)
- Podpisy dostarczonych komponentów OBS nie zastępują podpisów PlayTape. Podpis pokazuje tożsamość wydawcy, a ostrzeżenie SmartScreen nadal może się pojawić przy pierwszym wydaniu. [Microsoft Learn](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation)

## Decyzja o publikacji

Do publikacji przyjmujemy wyłącznie przetestowany instalator z odpowiadającym kodem źródłowym oraz notatkami PL/EN. Utrata nagrania, brak startu, brak odtwarzalnego eksportu, naruszenie folderu gry albo brak dostępu do źródeł wstrzymują wydanie. Problemy kosmetyczne i ograniczenia sprzętowe można publikować jako znane ograniczenia po sprawdzeniu podstawowej ścieżki.

Mamy lokalne testy jednostkowe i izolowane uruchomienia UI. Nowa ścieżka skompilowała instalator roboczy `0.19.0-m12` (około 151 MiB), sprawdziła skład stagingu i wyliczyła SHA-256. Pełna instalacja tej paczki na czystym Windowsie pozostaje do wykonania. Zrzuty z Mirage pokazują rzeczywisty klip otwarty w edytorze, a test nagrywania gry przez zainstalowaną wersję pozostaje do wykonania. Publiczny tag i instalator alpha mają powstać po zamknięciu powyższych bram.
