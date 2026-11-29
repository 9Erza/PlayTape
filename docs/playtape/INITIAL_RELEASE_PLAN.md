# Pierwsze wydanie PlayTape

**Proponowana wersja** `0.20.0-alpha.1` · Windows 11 x64 · GitHub Prerelease

**Audyt** 2026-11-29 · baza `104463019` · obecna wersja robocza `0.19.0-m12`

Kolejka do wdrożenia i kryteria techniczne są w [promptcie dla OpenCode](OPENCODE_INITIAL_RELEASE.md). Stan implementacji REL-09 śledzi [PR #142](https://github.com/9Erza/PlayTape/pull/142).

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

## Kolejność wdrożenia

1. Przejrzyj REL-09 i przygotuj poprawki kreatora, eksportu i deinstalatora jako osobne PR-y. Testy poszczególnych funkcji można wykonać na danych syntetycznych przed złożeniem instalatora alpha.
2. Złóż jeden kandydat wewnętrzny z konkretnego commita. Przypnij do wyników jego pełną wersję i SHA-256. Jeśli zmienia się kod, metadane lub podpis, oznacz kolejny kandydat i powtórz odbiory, na które zmiana wpływa.
3. Wykonaj odbiór końcowy z pobranego instalatora. Zbierz wyniki pilotażu, sprawdź odpowiadające źródła i przygotuj notatki oraz odnośniki PL/EN. Publiczny tag i publikacja wymagają decyzji właściciela.

## Matryca odbioru kandydata

Odbiór odbywa się na fizycznym Windows 11 x64 bez zakładania dodatkowego konta.
Używaj tymczasowej instalacji i oddzielnej konfiguracji PlayTape. Lokalna
weryfikacja bez instalacji używa `-InstallerOnly -NoInstall`. Statyczny PASS
oraz uruchomienie z izolacją konfiguracji są osobnymi wynikami.

| Obszar | Minimalny dowód |
| --- | --- |
| Instalacja i pierwszy start | Windows 11 x64, zwykłe konto, bez OBS i zewnętrznego FFmpeg w PATH. Uruchomienie z menu Start, kreator PL i EN, zapis w działającym katalogu Unicode. Odrzucony niedostępny katalog pozwala ponowić wybór. |
| Okno i zasobnik | Przeciąganie za tytuł i wolną część nagłówka, przyciski okna, maksymalizacja względem paska zadań, przywracanie z zasobnika oraz ponowny start bez utraty ustawień. Sprawdź skalowanie 100% i 125%. |
| Nagranie i powtórka | Źródło kontrolne daje obraz i oczekiwane ścieżki dźwięku. Nagranie ręczne oraz powtórka ze skrótu trafiają do wybranego folderu i biblioteki. Tester potwierdza też przebieg na wspieranej grze innej niż CS2. |
| Eksport i błędy | Przycięty MP4 odtwarza się w zewnętrznym odtwarzaczu. Zmierz pliki z presetów 10 i 50 MB. Anulowanie, niedostępny folder, brak miejsca oraz utrata źródła dają czytelną informację. Oryginalny klip pozostaje dostępny. |
| Aktualizacja i deinstalacja | Użyj poprzedniego instalatora testowego i aktualnego kandydata. Sprawdź zachowanie nagrań, ścieżki eksportu, profilu i skrótów. Deinstalator usuwa aplikację i jej skróty. Nagrania użytkownika dają się nadal otworzyć. Sprawdź współistnienie z OBS na osobnym środowisku testowym. |
| Pobranie i zaufanie | Końcowy instalator i EXE aplikacji mają oczekiwany podpis. Pobranie po docelowym URL daje porównywalny SHA-256. Bez logowania można pobrać instalator i odpowiadające źródła. |

Wynik zapisuj jako `PASS`, `FAIL` albo `NOT TESTED` wraz z commitem,
wersją instalatora, systemem i użytym źródłem. Podaj ścieżkę do logu
lub krótkie kroki odtworzenia. Zrzut UI i test syntetyczny zapisuj jako
oddzielne dowody od testu zainstalowanej aplikacji w grze.
