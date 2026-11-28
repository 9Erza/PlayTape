# Przebudowa PlayTape

## Cel

Po uruchomieniu PlayTape od razu widać stan przechwytywania, sposób zapisania klipu i drogę do biblioteki. Po zapisaniu klip można szybko obejrzeć, skrócić i wyeksportować. Studio i szczegóły techniczne są dostępne przy odpowiednich działaniach, a domyślny widok pozostaje czytelny w zwykłej sesji gry.

## Wspólny układ

- Nawigacja po lewej identyfikuje aktywny widok. Stały nagłówek pokazuje kontekst i stan powtórek. Linki projektu i wsparcia są w stopce nawigacji.
- Główne powierzchnie zaczynają się na wspólnej osi. Elementy równorzędne mają równą szerokość, wspólne krawędzie i jednakowe odstępy. Wideo zachowuje proporcje.
- Ciemne neutralne tła, jasna typografia i akcent z logo tworzą hierarchię. Kolor statusu ma odpowiednik w tekście. Każdy panel ma jedną dominującą akcję w danym stanie.
- Stany pusty i błędu oraz widoczny fokus klawiatury są częścią projektu. Krótsze okno przewija zawartość, a długie nazwy i tłumaczenia mają miejsce na zawinięcie lub elipsę.

## Kolejność prac i kryteria odbioru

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

### UX-22 · Ustawienia, kreator i Studio

- Podzielić ustawienia między nagrywanie, dźwięk, skróty i opcje zaawansowane. Ujednolicić etykiety, formularze i przyciski w kreatorze oraz dialogach.
- Ułożyć Studio wokół podglądu, listy źródeł i miksera. Odtworzyć przypadki ST-01 i ST-02 z backlogu. Przełączanie trybu zaawansowanego pozostaje funkcją ustawień.
- Odbiór z klawiaturą i przy 125% skalowania Windows. Sprawdzić ustawienia zapisu, skróty, źródła i profile po ponownym uruchomieniu.

### UX-23 · Przebieg w grze i wydajność

- Sprawdzić ścieżkę gra → bufor → klip → biblioteka → przycięcie → gotowy plik według listy testów ręcznych. Zmierzyć CPU/RAM w spoczynku i FPS/frametime w grze z buforem włączonym i wyłączonym.
- Odbiór na dwóch rzeczywistych grach z różnymi metodami przechwytywania. Sprawdzić opóźnienia otwierania i przewijania biblioteki z co najmniej 300 klipami. Wyniki pomiarów, sprzęt i ograniczenia zapisać w statusie projektu.

### UX-24 · Materiały projektu i paczki

- Z gotowego interfejsu wykonać aktualne zrzuty dla README i podstrony erza.studio. Zbudować lokalny ZIP i instalator i uruchomić weryfikację paczek.
- Odbiór po przejściu ścieżki instalacja → pierwsze uruchomienie → zapis → eksport → odinstalowanie. Publikacja paczek i aktualizacja strony zależą od decyzji właściciela o udostępnieniu projektu.
