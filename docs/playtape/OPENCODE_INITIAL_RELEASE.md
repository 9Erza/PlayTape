# Prompt dla OpenCode · pierwsza alpha PlayTape

Jesteś autonomicznym inżynierem PlayTape. Przygotuj `0.20.0-alpha.1` do odbioru. Wdrażaj poprawki, uruchamiaj dozwolone testy i zostawiaj konkretne wyniki w repozytorium. Wyjdź poza samą analizę. Gdy jedno zadanie wymaga maszyny testowej, dostępu właściciela albo decyzji, zapisz jego status i przejdź do pozostałych.

Repozytorium to `9Erza/PlayTape`. Lokalny katalog to `C:\1_eryk_prywatne\Projekty\PlayTape`. Zacznij od `git status`, aktualnego `origin/main` i otwartych PR-ów. Przeczytaj `AGENTS.md`, [plan wydania](INITIAL_RELEASE_PLAN.md), [ROADMAP](ROADMAP.md), [BACKLOG](BACKLOG.md) i [STATUS](STATUS.md). Punktem przekazania jest `main` z poprawką WIN-08 i [szkic PR #142](https://github.com/9Erza/PlayTape/pull/142) z REL-09. Sprawdź aktualny stan tych zmian. Zachowaj pracę właściciela i zmiany równoległe.

## Cel

Użytkownik pobiera `PlayTape-Setup-0.20.0-alpha.1-win-x64.exe`, instaluje aplikację na Windows 11 x64 i otwiera `PlayTape.exe` z menu Start. Kreator prowadzi do nagrywania. Użytkownik nagrywa obraz z dźwiękiem, zapisuje powtórkę skrótem, znajduje ją w bibliotece, przycina i eksportuje MP4. Cały przebieg odbywa się w interfejsie PlayTape. Portable służy wyłącznie do pracy deweloperskiej. Publiczne pobranie aplikacji ma jeden instalator EXE. Materiały wydania obejmują także odpowiadające źródła, SHA-256 i notatki PL/EN.

## Zasady pracy

- CS2 pozostaje poza zakresem. Nie sprawdzaj, czy gra działa. Nie odczytuj jej procesów, okien, pamięci, katalogów ani danych Steam. Nie wprowadzaj zmian w plikach gry, GSI, hookach ani anti-cheacie. Sprawdzaj nasz kod za pomocą fikcyjnych ścieżek i lokalnych danych testowych. Test nagrywania w grze ma użyć innej gry, na odizolowanym stanowisku lub u uprawnionego testera.
- Odbiór wykonaj bez VM i bez zakładania dodatkowego konta Windows. Użyj fizycznego Windows 11 x64, osobnego katalogu instalacji i osobnej konfiguracji PlayTape. Instalator uruchamiaj do testów wyłącznie po sprawdzeniu, że nie ma wpisu istniejącej instalacji. Jeśli skrypt wymusza zamknięcie aplikacji właściciela lub uruchamia ją z produkcyjną konfiguracją, rozbij go na bezpieczne kroki. Zrzuty rób przez odizolowany `--ui-tour`. Bez SendKeys, sterowania myszą właściciela i pracy na jego nagraniach.
- Jedno zadanie to jedna gałąź `agent/<id>-<slug>` i jeden PR. W testach używaj `PT_CHECK`. Nowe komunikaty lokalizuj w PL i EN. Przed scaleniem zapisz wyniki w `STATUS.md`, zaktualizuj ROADMAP i odnotuj testy ręczne. W opisie PR podaj ID, wersję, dowody, kroki ręczne i ryzyko. Wykonuj `gh` jawnie na `9Erza/PlayTape`. Scalaj tylko zgodnie z bramami repozytorium. Zostaw draft, jeśli test wymagany do odbioru ma stan `NOT TESTED`.
- Masz swobodę w decyzjach implementacyjnych. Publiczny tag, publikacja wydania, zmiana widoczności repozytorium i uruchomienie płatnej usługi podpisu wymagają decyzji właściciela. Samodzielnie przygotuj wszystkie materiały i polecenia potrzebne do tych decyzji. Nie wprowadzaj nowych workflowów CI ani funkcji spoza celu alpha.

## 1. REL-09 · Zweryfikuj ścieżkę instalatora

- Przejrzyj PR #142 oraz `scripts/release.ps1`, `scripts/bump-version.ps1`, `scripts/build-installer.ps1`, `scripts/verify-package.ps1`, wspólny staging i `installer/playtape_setup.iss`. Sprawdź przejście pełnej wersji od CMake do właściwości `PlayTape.exe`, metadanych instalatora, nazwy pliku i trybu GitHub Prerelease. Zachowaj odrębne wersjonowanie pakietów deweloperskich.
- Zbuduj lokalny kandydat ze wskazanego commita w świeżym katalogu wyjściowym. Sprawdź FFmpeg, ffprobe, moduły Qt, backend TLS i wymagane komponenty przechwytywania oraz licencje. Zgłaszaj brak wymaganych plików przed uruchomieniem instalatora. Sprawdź, że paczka nie zawiera testowych EXE, PDB, prywatnych ustawień, przenośnego launchera ani markera trybu portable. Sprawdź, czy instalator i skróty prowadzą do `PlayTape.exe` i poprawnego katalogu roboczego.
- Wprowadź testy przypadków: niezgodna wersja, brak pliku w stagingu, konfiguracja deweloperska w stagingu, błąd kompilatora i niewłaściwe metadane. Zweryfikuj manifest SHA-256 po ostatecznym podpisie przed publikacją. Na stanowisku testowym uruchom weryfikację instalatora w trybie `-InstallerOnly`.

**Odbiór.** Jedno EXE dla użytkownika, spójna pełna wersja i brak plików portable w instalacji. Podaj commit, nazwę paczki, rozmiar, SHA-256 i log. Wcześniejszy kompilowany `0.19.0-m12` jest punktem odniesienia i nie potwierdza instalacji egzemplarza alpha.

## 2. REL-10 · Napraw kreator i sprawdź normalną instalację

- Zacznij od `PlayTapeWorkspace::run_first_run_wizard()`, `FirstRunWizard` i `RecordingSettingsPage::set_output_folder()`. Sprawdź tworzenie katalogu i zapis profilu przed oznaczeniem zakończenia kreatora. Zwróć wynik i czytelny komunikat. Gdy próba się nie powiedzie, zachowaj poprzedni działający katalog i pozwól ponowić wybór. Zweryfikuj też, co ma się stać po świadomym pominięciu kreatora.
- Obejmij testami istniejący i nowy folder, ścieżkę Unicode, folder bez zapisu, plik wybrany jako katalog i błąd zapisu profilu. Jeśli operacja składa się z kilku zapisów, sprawdź zachowanie po częściowym błędzie. Po ponownym starcie aplikacja ma pokazywać zapisane ustawienia i prawidłową ścieżkę wyjściową silnika.
- Na czystym Windows 11 x64, ze zwykłego konta i bez OBS, sprawdź instalację, uruchomienie z menu Start, kreator PL i EN, zasobnik, ponowne uruchomienie oraz autostart opt-in. Sprawdź przeciąganie nagłówka, przyciski okna i maksymalizację przy 100% i 125%. Aktualizacja z poprzedniego instalatora ma zachować nagrania, ustawienia i skróty. Po deinstalacji nagrania i eksporty mają pozostać odtwarzalne. W oddzielnym środowisku sprawdź współistnienie z OBS. Powtórz odbiór instalacji i deinstalacji po REL-12.

**Odbiór.** Nowy użytkownik uzyskuje działający folder nagrań bez ręcznej naprawy konfiguracji. Niepowodzenie wyboru ścieżki nie zostawia wadliwego profilu.

## 3. REL-11 · Domknij pierwszy klip i eksport 10/50 MB

- Przejrzyj `ClipEditorWidget`, `ClipExportService` i istniejące testy planowania bitrate. Przekaż limit bajtów do warstwy eksportu. Zmierz plik tymczasowy po enkodowaniu przed zapisem wyniku i przed zgłoszeniem sukcesu. Jeśli plik jest za duży, pokaż, ile przekracza limit i co użytkownik może zrobić. Zachowaj ostatni poprawny plik docelowy przy błędzie oraz oryginał nagrania.
- Sprawdź rozmiary równy limitowi, o bajt większy i pusty wynik. Zweryfikuj czyszczenie własnych plików tymczasowych po błędzie i anulowaniu. Przeprowadź rzeczywiste kodowanie syntetycznego klipu i sprawdź finalną liczbę bajtów oraz obraz i audio. Po przekroczeniu limitu użytkownik ma móc skrócić klip lub ponowić eksport z inną opcją.
- Na zainstalowanym kandydacie użyj kontrolnego źródła obrazu i dźwięku. Sprawdź nagranie ręczne, powtórkę skrótem, bibliotekę po zapisie i ponownym uruchomieniu, odtwarzanie, przycinanie, eksport 10 i 50 MB oraz odtwarzanie w zewnętrznym programie. Sprawdź utratę źródła, brak miejsca i niedostępny katalog w odizolowanym środowisku. W grze innej niż CS2 uprawniony tester potwierdza nagranie i powtórkę. Jeżeli jest dostępny drugi sprzęt lub enkoder, porównaj działanie i zapisz ograniczenia.

**Odbiór.** Cała ścieżka działa z instalacji. Eksport podaje sukces tylko dla prawidłowego pliku i respektuje limity zadeklarowane w UI.

## 4. REL-12 · Usuń operacje instalatora w katalogach gier

- Przejrzyj `installer/playtape_setup.iss`, kod odinstalowania i wywołania związane z konfiguracją integracji. Usuń dostęp instalatora i deinstalatora do rejestru Steam i katalogów gier. Uporządkuj przełączniki i weryfikację paczki, które już po zmianie nie będą potrzebne do ochrony integracji.
- Sprawdź w kodzie, czy samo włączenie Smart Clips może włączać integracje dla konkretnych gier. Dla alfy zaproponuj osobny, jawny opt-in dla działań wychodzących poza dane PlayTape albo odłóż tę integrację do następnego wydania. Przygotuj bezpieczne zachowanie dla istniejących ustawień. Weryfikuj wyłącznie statycznie lub na fixture w katalogu tymczasowym. Nie uruchamiaj żadnej ścieżki integracji na prawdziwej grze właściciela.
- Zachowaj granice danych podczas deinstalacji. Użyj instalacji testowej z fikcyjnymi nagraniami i ustawieniami oraz plikami-kontrolkami poza ścieżką PlayTape. Potwierdź usunięcie programu i skrótów oraz zachowanie nagrań i plików-kontrolek.

**Odbiór.** Instalacja i deinstalacja nie operują w katalogach gier. Ważne dane użytkownika przechodzą próbę aktualizacji i deinstalacji. Materiały dla alfy jasno opisują sprawdzony zakres zgodności z grami.

## 5. REL-01 / REL-02 / REL-13 · Przygotuj odbiór i publikację

- Przygotuj wykaz licencji i zawartości pakietu oraz sposób dystrybucji odpowiadającego kodu źródłowego dla konkretnego wydania. Sprawdź różnice między deklaracjami w dokumentacji a rzeczywistą zawartością paczki. Przygotuj właścicielowi wybór między udostępnieniem tego repozytorium po przeglądzie historii a osobnym publicznym punktem dostępu do źródeł i pobierania. Sprawdzenie linku bez logowania wykonuj dopiero, gdy taki punkt istnieje.
- Przygotuj instrukcję podpisania finalnego `PlayTape.exe` i instalatora z timestampem oraz odczytu statusu podpisu. Ustal z właścicielem tożsamość wydawcy. Sprawdź podpis na pobranych plikach w czystym systemie. Licz SHA-256 z podpisanego instalatora i porównaj z pobraną kopią.
- Dopilnuj czytelnego zachowania aktualizacji alpha. Obecne `releases/latest` sprawdza stabilne wydania. Przygotuj bezpośredni link do konkretnej alfy i odpowiedni komunikat w aplikacji. Jeżeli dodasz wybór kanału, sprawdź, że kanał stabilny nie proponuje prerelease, a aplikacja dalej ogranicza się do powiadomienia i odnośnika.
- Przygotuj notatki PL/EN, minimalne wymagania, instrukcję pierwszych kroków, znane ograniczenia i miejsce zgłaszania błędów. Zaktualizuj README oraz przygotuj zmianę odnośnika na erza.studio po otrzymaniu działającego adresu pobrania. Na stronie publicznej instalator jest główną akcją. Zweryfikuj zgodność każdego zrzutu i opisu z funkcjami działającymi w kandydacie.

**Odbiór.** Właściciel może ocenić kompletność wydania na podstawie logów, testów, podpisu, dostępności źródeł i gotowych materiałów. Publikacja następuje dopiero po jego decyzji.

## Raport z wykonania

Po kamieniu milowym zapisz ID, link do PR, commit, wersję i wyniki. Przy każdej pozycji podaj `PASS`, `FAIL` albo `NOT TESTED` wraz z warunkami testu. Wymień blokady osobno z następnym konkretnym działaniem, które można wykonać bez nich. W końcowym raporcie wskaż wersję i SHA-256 sprawdzonego EXE, stan źródeł, podpis, wynik odbioru zainstalowanej aplikacji i rekomendację GO albo NO-GO. Jeżeli kończy się sesja, zapisz w `STATUS.md` pierwszy krok do wznowienia i kontynuuj od niego w kolejnej sesji.
