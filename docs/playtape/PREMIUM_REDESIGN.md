# Przebudowa PlayTape

## Cel

Po uruchomieniu PlayTape od razu widać stan przechwytywania, sposób zapisania klipu i drogę do biblioteki. Po zapisaniu klip można szybko obejrzeć, skrócić i wyeksportować. Studio i szczegóły techniczne są dostępne przy odpowiednich działaniach, a domyślny widok pozostaje czytelny w zwykłej sesji gry.

## Wspólny układ

- Nawigacja po lewej identyfikuje aktywny widok. Stały nagłówek pokazuje kontekst i stan powtórek. Linki projektu i wsparcia są w stopce nawigacji.
- Główne powierzchnie zaczynają się na wspólnej osi. Elementy równorzędne mają równą szerokość, wspólne krawędzie i jednakowe odstępy. Wideo zachowuje proporcje.
- Ciemne neutralne tła, jasna typografia i akcent z logo tworzą hierarchię. Kolor statusu ma odpowiednik w tekście. Każdy panel ma jedną dominującą akcję w danym stanie.
- Stany pusty i błędu oraz widoczny fokus klawiatury są częścią projektu. Krótsze okno przewija zawartość, a długie nazwy i tłumaczenia mają miejsce na zawinięcie lub elipsę.

## Kolejność prac i kryteria odbioru

Bieżącą kolejność określa tabela „Przebudowa produktu” w [ROADMAP.md](ROADMAP.md).
Karty wymagające gry albo sprzętu właściciela blokują tylko zależne wydanie, więc równolegle można wykonywać niezależne prace produktowe.


### WIN-01 · Okno Windows

- Zachować systemowe przyciski, menu okna i Snap. Dopasować barwę paska tytułu do nagłówka PlayTape i użyć natywnego przeciągania tylko poza przyciskami w nagłówku.
- Przy odtwarzaniu nadmiernego lub przesuniętego okna dopasować jego ramkę do obszaru roboczego wyświetlacza. Maksymalizacja używa obszaru roboczego Windows.
- Tura zapisuje obszar roboczy, prostokąt klienta po maksymalizacji i wynik przywrócenia. Dodatkowa macierz wielu monitorów, możliwych położeń paska zadań i DPI należy do QA-01.

### UX-19 · Nawigacja i przechwytywanie

- Oficjalne logo nad nawigacją. Stałe położenie tytułu widoku, statusu i zapisu klipu w nagłówku.
- Ekran startowy daje równą powierzchnię przechwytywaniu i ostatniemu klipowi. Nagrywanie oraz dźwięk mają bezpośrednie przejścia do właściwych ustawień.
- Tryby oczekiwania, ręcznego bufora, aktywnej gry i zapisywania pokazują dostępne akcje oraz długość bufora z ustawień. Ostatni klip prowadzi do odtwarzania, edycji lub biblioteki. W pustej bibliotece widoczny jest następny krok.
- Odbiór po pełnej kontroli Windows i sprawdzeniu widoków w EN i PL z klipem oraz bez klipu. Test widgetu sprawdza dostępność przycisków i przekazywanie akcji.

### UX-20 · Edytor i eksport

- Oddzielić obszar wideo i osi czasu od panelu decyzji. Zakres, preset, ścieżki dźwięku i eksport mają czytelne etykiety. Pasek odtwarzania jest zgrupowany i wycentrowany.
- Dokładny zakres i przewidywany rozmiar są widoczne przed eksportem. Kontrolki odzwierciedlają przebieg eksportu, anulowanie, błąd i sukces.
- Odbiór na klipie z paskiem klatek i w pustym edytorze, w tym eksport, anulowanie, skróty i nawigacja klawiszem Tab. Przy 1280×720 oś czasu i główna akcja są dostępne bez przewijania poziomego.

### UX-20b · Pusty edytor

- Bez otwartego klipu edytor pokazuje komunikat i powrót do biblioteki. Oś, transport i panel zakresu pojawiają się po załadowaniu materiału.
- Odbiór po otwarciu i zamknięciu klipu oraz w turze na pustej bibliotece.

### UX-21 · Biblioteka

- Zbudować spójny nagłówek wyników, pasek filtrów i regularną siatkę klipów z miniaturami 16:9. Umieścić odtwarzanie i edycję przy materiale, a operacje na pliku w czytelnym menu.
- Zachować filtr i pozycję klipu po powrocie z edycji. Zaprojektować stany pierwszego uruchomienia, braku wyników i brakującego pliku.
- Odbiór z klipami o długich nazwach, różnymi grami i grupami dat. Sprawdzić klawiaturę, odtwarzanie i filtrowanie. Pomiar przewijania dużej biblioteki należy do UX-23.

### UX-25 · Stopka projektu

- W podstawowym stanie stopki mają być widoczne wersja i dwa skróty ikonowe. GitHub prowadzi do repozytorium PlayTape, Buy Me a Coffee do wsparcia 9Erza. Menu skupia erza.studio, profil autora i „O programie” oraz zachowuje skróty.
- Ikony, podpowiedzi i nazwy dla czytnika ekranu muszą działać w PL/EN i z klawiatury. Odbiór obejmuje oba stany stopki, poprawne adresy i zachowanie podczas maksymalizacji.

### UX-22a · Ustawienia nagrywania i aplikacji

- Zacznij od kart Nagrywanie i Aplikacja. Grupuj ustawienia według decyzji użytkownika. Najczęstsze operacje, takie jak długość powtórki i folder nagrań, pokaż przed ustawieniami enkodera i parametrów jakości.
- Użyj stałej osi etykiet, spójnych wysokości pól i ograniczonej szerokości formularza na dużych ekranach. Przy mniejszej szerokości przenieś pole pod etykietę. Przewijanie dotyczy treści, a nawigacja pozostaje dostępna.
- Dla opcji zmieniających zachowanie w bieżącej sesji pokaż, czy zmiana działa od razu, przy następnym uruchomieniu bufora lub po wymaganym zastosowaniu ustawień. Testuj istniejące profile i odczyt ustawień po restarcie.
- Odbiór w 1280×720 i 1920×1080 w PL/EN. Dodatkowy przypadek to 125% DPI. Test klawiatury obejmuje cały formularz, walidację ścieżki w katalogu testowym i widoczny fokus.

### UX-22b · Dźwięk, skróty i pierwsze uruchomienie

- Rozdziel źródła dźwięku gry, systemu i mikrofonu. Pokazuj stan urządzenia oraz wyciszenia. Przetestuj brak urządzenia i jego ponowne podłączenie w miarę dostępności sprzętu.
- Dodaj czytelne wskazanie konfliktu skrótu przed zapisem i możliwość wyczyszczenia przypisania. Sprawdź istniejące ustawienia, cofnięcie zmian i skróty z modyfikatorami.
- Skróć kreator do niezbędnych decyzji dotyczących bufora, folderu i skrótu. Po ukończeniu użytkownik powinien wiedzieć, jak zrobić pierwszy klip. Sprawdź przerwanie i ponowne uruchomienie bez utraty wcześniejszych ustawień.

### UX-22c · Studio

- Za podstawę przyjmij podgląd, zgrupowane akcje źródeł i mikser. Najważniejsza treść pozostaje widoczna przy małym oknie. Zachowaj oddzielny tryb Classic.
- Odtwórz ST-01 i ST-02. Sprawdź tworzenie i zmianę nazwy źródła, fokus, zaznaczenie, blokadę, kolejność oraz ponowne otwarcie profilu. Użyj lokalnych źródeł demonstracyjnych w portable.
- Sekcje, których aktualnie nie widać, powinny wstrzymywać własne kosztowne odświeżanie. Zmiany stanu przechwytywania testuj niezależnie od jego prezentacji.

### QA-01 · Macierz okna i dostępności

- Sprawdź normalne okno, maksymalizację, przywracanie, Snap, przeciąganie pustym nagłówkiem, podwójne kliknięcie, zasobnik i powrót do Classic. Kluczowe skróty to Alt+Spacja, Alt+F4 i Tab.
- Uruchom turę na bieżącym ekranie i sprawdź wynik w window_geometry.txt. Jeśli jest sprzęt, przetestuj przejście między ekranami na 100% i 125% lub 150% DPI, monitor po lewej i pasek zadań z autoukrywaniem. Brakujące kombinacje opisz jako NOT TESTED.
- Odbiór oznacza brak zasłoniętych elementów, zgodny rozmiar po przywróceniu i przewidywalny fokus. Jeżeli konfiguracja wymaga zmian w systemie właściciela, jest to test ręczny.

### UX-26 · Odzyskiwanie po błędzie zapisu lub eksportu

- Użytkownik ma zobaczyć, jaki krok zawiódł, i dostać możliwy następny ruch. Obsłuż brak dostępu do pliku, pełny dysk, rozłączone urządzenie i niedostępny enkoder bez utraty oryginalnego klipu.
- Dodaj ponowienie, jeśli wynik jest powtarzalny i wejście nadal istnieje. Nowy plik zapisuj atomowo. Anulowanie i ponowienie nie mogą tworzyć duplikatów ani zostawiać tymczasowego wyniku. Odbiór przez testy na katalogu tymczasowym.

### UX-27 · Porządkowanie biblioteki

- Zaprojektuj wielokrotne zaznaczanie i operacje, które nie wymagają otwierania każdego klipu osobno. Zacznij od ulubionych albo kopiowania zaznaczonych plików. Zachowaj pozycję i aktualny filtr po operacji.
- Operacje trwałe i porządkowanie pojemności wymagają ochrony nagrań oraz właściwego Kosza z dotychczasowych reguł. Sprawdź częściowy błąd, brakujący plik i co najmniej 300 pozycji.

### UX-23 · Przebieg w grze i wydajność

- Sprawdzić ścieżkę gra → bufor → klip → biblioteka → przycięcie → gotowy plik według listy testów ręcznych. Zmierzyć CPU/RAM w spoczynku i FPS/frametime w grze z buforem włączonym i wyłączonym.
- Odbiór na dwóch rzeczywistych grach z różnymi metodami przechwytywania. Sprawdzić opóźnienia otwierania i przewijania biblioteki z co najmniej 300 klipami. Wyniki pomiarów, sprzęt i ograniczenia zapisać w statusie projektu.

### UX-24 · Materiały projektu i paczki

- Z gotowego interfejsu wykonać aktualne zrzuty dla README i podstrony erza.studio. Zbudować lokalny ZIP i instalator i uruchomić weryfikację paczek.
- Odbiór po przejściu ścieżki instalacja → pierwsze uruchomienie → zapis → eksport → odinstalowanie. Publikacja paczek i aktualizacja strony zależą od decyzji właściciela o udostępnieniu projektu.
