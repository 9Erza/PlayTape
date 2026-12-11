# Pierwsze wydanie PlayTape

**Cel** PlayTape `0.20.0-alpha.1` dla Windows 11 x64. Jeden zwykły instalator
na bieżące konto, skrót w menu Start, nagrania i klipy lokalnie. Premierę
planujemy jako prerelease po odbiorze.

**Stan 2026-12-11** Aktualne: [odbiór w 15 minut](release/ALPHA_ACCEPTANCE_CHECKLIST.md) (zastępuje scenariusz
niżej), [brakujące źródła](release/DEPENDENCY_SOURCES.md), notatki w `release/`. Nowy instalator nie jest jeszcze
zbudowany.

**Stan 2026-11-29** Poprawiona alfa jest zainstalowana na komputerze właściciela.
Pakiet zawiera próbniki AMD AMF, NVIDIA NVENC i Intel Quick Sync. Na RX 9070 XT
potwierdzono rekomendację AV1 w kreatorze, nagranie i 16-sekundową powtórkę
z syntetycznego źródła. Zwykły przebieg w grze i interaktywny eksport z
zainstalowanej aplikacji są jeszcze otwarte.
[Dowody i pełna checklista](release/ALPHA_ACCEPTANCE_CHECKLIST.md)

## Eryk · odbiór na Twoim Windowsie

Scenariusz zajmuje około 15 minut. Użyj obecnej instalacji, zwykłego konta
i gry innej niż CS2. Na czas odbioru zostaw integrację CS2 wyłączoną.

1. Z menu Start uruchom **PlayTape**. W kreatorze wybierz folder, np.
   `Filmy/PlayTape – test ąćęł`, zaznacz **Lekką** i zostaw **AMD AMF AV1**.
   Po zakończeniu oczekuj **AV1 · 720p / 30 FPS** na monitorze co najmniej 720p.
   Zamknij okno i uruchom aplikację ponownie. Sprawdź, czy ustawienia zostały.
2. Otwórz inną grę. Uruchom bufor, poczekaj co najmniej 30 sekund i użyj skrótu
   pokazanego w nagłówku. Odtwórz klip z zakładki **Klipy**. Potwierdź obraz
   i oczekiwany dźwięk. Jeśli chcesz sprawdzić mikrofon, włącz go w kreatorze.
3. Przytnij kopię klipu i wyeksportuj presetami **10 MB** i **50 MB**.
   Otwórz oba MP4 poza PlayTape. Oczekiwany rozmiar to najwyżej
   **10 000 000 B** i **50 000 000 B**. Oryginalny klip ma pozostać w bibliotece.
4. Przeciągnij okno za wolny fragment nagłówka, zmaksymalizuj i przywróć.
   Sprawdź, czy pasek zadań jest dostępny i czy okno można zamknąć albo
   przywrócić z zasobnika zgodnie z ustawieniem.
5. Podeślij wynik: **kreator / powtórka / eksport 10 MB / eksport 50 MB / okno**
   jako PASS lub FAIL. Przy FAIL podaj grę, moment wystąpienia i log z
   **Ustawienia → Diagnostyka → Otwórz katalog logów**.

Repozytorium jest publiczne (2026-12-11), więc instalator i źródła trafią na
jego GitHub Releases. Przed publikacją potrzebna jest decyzja, jaka tożsamość
wydawcy podpisze PlayTape. Po zebraniu wyników właściciel zatwierdza publikację.

## Prace techniczne w kolejności

| Etap | Zadanie | Kryterium |
| --- | --- | --- |
| 1 | Wspólny kandydat na bazie zmian REL-01 i REL-09–16 | Jeden sprawdzony commit, jeden instalator x64, źródła z tego samego commita, manifest SHA-256. |
| 2 | Odbiór bieżącej instalacji | Wynik scenariusza właściciela. Rozpoznanie enkodera, zapis powtórki i oba eksporty w normalnej sesji. |
| 3 | Ograniczenia sprzętowe i regresje | Sprawdzić sprzętowe H.264 oraz co najmniej jednego dodatkowego dostawcę GPU. Nieweryfikowane konfiguracje wpisać do ograniczeń premiery. Weryfikacja aktualizacji, deinstalacji i danych w pełnej checkliście. |
| 4 | Źródła i podpis | Domknąć pokrycie źródłowe zależności, przygotować publiczny punkt pobrania, podpisać aplikację i instalator oraz przeliczyć sumy. |
| 5 | Publikacja po zatwierdzeniu | Tag `v0.20.0-alpha.1` z zatwierdzonego commita, notatki PL i EN, działające pobranie instalatora i źródeł bez logowania. Po sprawdzeniu linków zaktualizować README i erza.studio. |

Build, testy syntetyczne i test na fizycznym Windowsie zapisujemy jako osobne
dowody. Jeżeli zmienia się kod lub podpis, przelicz artefakty i powtórz
testy w obszarze zmiany. Błąd uruchomienia, utrata nagrania, niedziałający
eksport albo niedostępne źródła wstrzymują publikację.

[Materiały wydania](ALPHA_RELEASE_MATERIALS.md) ·
[Pełna checklista](release/ALPHA_ACCEPTANCE_CHECKLIST.md) ·
[Roadmap](ROADMAP.md)

## Po pierwszej alfie

1. Naprawić zgłoszenia dotyczące pierwszego uruchomienia, zapisu klipów,
   urządzeń audio i aktualizacji.
2. Zmierzyć wpływ bufora na czas renderowania klatek, CPU i RAM przy
   720p30 oraz 1080p60. Zebrać wyniki dla AMD, NVIDIA i Intel.
3. Uporządkować stany błędów i komunikaty w Przechwytywaniu, Bibliotece
   i Edytorze. Sprawdzić skalowanie 100% i 125% po zmianach layoutu.
4. Przejść do bety po stabilnym odbiorze na kilku konfiguracjach.
