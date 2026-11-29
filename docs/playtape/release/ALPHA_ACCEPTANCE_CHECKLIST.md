# PlayTape 0.20.0-alpha.1 - checklista odbioru na czystym Windows

**Przeznaczenie:** odbiór instalatora przez właściciela lub upoważnionego testera.
**Kandydat:** `d72b094ca` (gałąź `agent/alpha-candidate`).
**Wersja:** `0.20.0-alpha.1`, Windows 11 x64.

| Artefakt | Plik | Rozmiar | SHA-256 |
|---|---|---|---|
| Instalator | `PlayTape-Setup-0.20.0-alpha.1-win-x64.exe` | 148,65 MB | `1f8df189894375b5b27435a63699fa7f756cb4a6733776e96e583efed0be7164` |
| Źródła | `dist/alpha-sources-complete/PlayTape-0.20.0-alpha.1-sources.zip` | 36,83 MiB | `79bfa6ac234c47ed19ac5b1f12f8d57c26de5bca5096266899ca861c2347f0ad` |

Wynik każdego punktu zapisz jako **PASS**, **FAIL** albo **NOT TESTED**, z datą, systemem,
ścieżką logu/zrzutu i krótkim opisem. Nie wpisuj PASS bez wykonania kroku.

## Pakiet QA po REL-14 i REL-15

Instalator w dist/alpha-rel15-audit zawiera obie poprawki. Wersja pozostaje
0.20.0-alpha.1. Weryfikacja statyczna oraz cicha instalacja i deinstalacja na fizycznym Windowsie: **PASS**. SHA-256 pliku EXE to
561d826f3f176e84d0861f386c4e6f98a49b98d96423e9fdcc1d0e4c4c86862e.
Instalator jest niepodpisany. Tabela na górze opisuje wcześniejszy kandydat
d72b094ca. Przed publikacją trzeba zbudować odpowiadające źródła i ostateczny
instalator z docelowego commita oraz zaktualizować sumy w materiałach wydania.

## Pakiet QA po REL-16

Instalator w dist/alpha-rel16-audit zawiera trzy próbniki sprzętowe i
poprawiony kreator. SHA-256 instalatora dla Windows x64 to
a4332980c5d385165cee996bc450fe1eb57a861373904a90a8b4ac7197af0ce3.
PASS weryfikacji statycznej, 12 guardów i pełnej suity PlayTape.

Na RX 9070 XT kreator PL pokazał AMD AMF AV1 jako zalecany oraz Lekką
720p30 (scratch/rel16-hardware-tour-pl-PL/screens/wizard_4.png).
Z kopii pakietu zapisano syntetyczne nagranie i powtórkę 16,02 s (AV1 oraz
AAC, pełne dekodowanie). Dowód w katalogu
scratch/alpha-rel16-av1-capture-ef4571b1872e4936b457c25e62cf1b04.
Test nie korzystał z gry ani rzeczywistego skrótu globalnego. Odbiór
instalacji tego pakietu i testy GPU Intel/NVIDIA pozostają otwarte.

## Częściowy odbiór na fizycznym Windowsie

2026-11-29 · Windows 11 Pro, kompilacja 26300 · konto bez podniesionych uprawnień.
Instalator był uruchamiany w trybie cichym, z osobnym tymczasowym katalogiem
instalacji i wyłączonymi skrótami. Aplikacja pozostała zamknięta.

| Test | Wynik | Dowód lokalny |
|---|---|---|
| Instalacja alfy, sprawdzenie zainstalowanych modułów i odinstalowanie | **PASS** | `scratch/alpha-physical-install-65754e1736e44265aa960bf64ea955d0/verify.log` |
| Upgrade `0.19.0-m12` → `0.20.0-alpha.1`, zgodność SHA-256 zainstalowanego EXE ze stagingiem, usunięcie wpisu instalacji podczas deinstalacji | **PASS** | `scratch/alpha-physical-upgrade-1df147d4c1d04188bac31ff92c6f42c1/` |
| Przetrwanie kontrolnego pliku nagrania poza katalogiem aplikacji po aktualizacji i deinstalacji | **PASS** | ten sam przebieg upgrade'u, niezmieniony SHA-256 pliku |
| FFmpeg i ffprobe z paczki, syntetyczny MP4 z obrazem H.264, dźwiękiem AAC i nazwą Unicode | **PASS** | narzędzia z paczki z ograniczonym PATH |
| Pełna suita `test-playtape-core` z buildu alpha | **PASS**, 0 awarii testów | `scratch/alpha-core-tests-30b6cc9aa5e8404ca5aa3e7ee606b127/core-tests.log` |

W kolejnym przebiegu na tym samym koncie instalator utworzył tymczasową
grupę menu Start. Zweryfikowano docelowy EXE i katalog roboczy skrótu.
Zainstalowany EXE przeszedł odizolowany `--ui-tour` w PL i EN. Każdy
przebieg zapisał 52 zrzuty, w tym strony kreatora i edytor z syntetycznym klipem.
Geometria okna **PASS** w obu językach. Deinstalacja usunęła skrót i wpis
instalacji. Dowody w `scratch/alpha-installed-ui-10c98717082f4e56a2c7585c7e3d7d7c/`.

Zainstalowana aplikacja w tymczasowej konfiguracji zapisała syntetyczne
nagranie i powtórkę przez lokalny WebSocket z hasłem. Oba pliki zawierają
dekodowalne wideo i audio. Dowody w katalogu
scratch/alpha-installed-capture-095b5ed4742444f1a864dfb811126bef.
Ten przebieg ujawnił brak próbnika Intel Quick Sync (REL-14).

Instalator po poprawce REL-14 przeszedł weryfikację statyczną, cichą instalację
i deinstalację. Start nie zgłosił błędu próbnika. Nagranie i powtórka z kolejnego
przebiegu dały się zdekodować. Kontroler testowy zakończył ten proces po
przekroczeniu limitu oczekiwania na zamknięcie. Wynik zwykłego zamknięcia
wciąż wymaga odrębnego testu. Dowody w katalogu
scratch/alpha-installed-capture-a7837b80e38242d3971c80a36f25acbf.

Eksport obu presetów z widżetu edytora na zapisanej powtórce początkowo
dał **FAIL** przez niedostępny NVENC (REL-15). Po poprawce oba presety
użyły zapasowego enkodera programowego i dały **PASS**. Każdy wynik ma
1 606 843 B, dekodowalne H.264 i AAC, a SHA-256 źródła pozostał bez zmian.
Wynik z testu widżetu jest w katalogu
scratch/alpha-editor-export-3e08a52a806a4c649eb4efb56b3be9e7.
Ręczny eksport z zainstalowanego EXE pozostaje **NOT TESTED**.

Instalacja interaktywna, zwykły start przez skrót, zapis ustawień w kreatorze,
nagrywanie z gry i zapis skrótem pozostają **NOT TESTED**.

## 0. Środowisko i bezpieczeństwo

- [ ] Fizyczny Windows 11 x64. Testy izolowane można wykonać na bieżącym koncie
      z osobnym katalogiem instalacji, unikalną grupą menu Start i tymczasowym
      profilem PlayTape. Odbiór standardowego startu wymaga odrębnego wyniku.
      Zapisz wersję systemu (`winver`), GPU, sterownik i skalowanie (100% / 125%).
- [ ] Zachowaj istniejącą konfigurację PlayTape. W przebiegu izolowanym wyłącz
      wykrywanie gier, Smart Clips i automatyczny bufor. CS2, Steam, GSI i
      anti-cheat pozostają poza testem.
- [ ] Wykonaj oddzielne przebiegi czystej instalacji i aktualizacji. Przed każdym
      sprawdź, czy poprzedni test usunął własne skróty i wpis instalacji. Użyj
      oddzielnych katalogów testowych oraz kontrolnych nagrań.
- [ ] Skopiuj na stanowisko testowe kandydata, `0.19.0-m12` (test upgrade'u),
      archiwum źródeł i sumy SHA-256.
      Nie pobieraj artefaktów z nieistniejącego jeszcze publicznego linku.

## 1. Weryfikacja plików przed instalacją

```powershell
Get-FileHash .\PlayTape-Setup-0.20.0-alpha.1-win-x64.exe -Algorithm SHA256
Get-FileHash .\PlayTape-0.20.0-alpha.1-sources.zip -Algorithm SHA256
(Get-Item .\PlayTape-Setup-0.20.0-alpha.1-win-x64.exe).VersionInfo |
  Format-List ProductName,ProductVersion,FileVersion
Get-AuthenticodeSignature .\PlayTape-Setup-0.20.0-alpha.1-win-x64.exe |
  Format-List Status,StatusMessage,SignerCertificate
```

- [ ] SHA-256 instalatora i źródeł zgadzają się z tabelą powyżej.
- [ ] `ProductName` = `PlayTape`, `ProductVersion` = `0.20.0-alpha.1`.
- [ ] W katalogu instalacji (`bin\64bit`) są `libobs-d3d11.dll` i `libobs-winrt.dll`; bez nich
      aplikacja nie zainicjuje grafiki/przechwytywania.
- [ ] Podpis: **NOT TESTED** do decyzji o certyfikacie (REL-02). Po podpisaniu sprawdź
      `Status = Valid`, nazwę wydawcy i timestamp; dopiero wtedy przelicz SHA-256.

## 2. Instalacja i pierwszy start

- [ ] Uruchom instalator, zainstaluj dla bieżącego użytkownika, standardowa lokalizacja.
      Zapisz ekran powitalny, katalog instalacji i czas instalacji.
- [ ] Uruchom `PlayTape.exe` z menu Start (nie z katalogu buildu).
- [ ] Kreator po polsku: wybierz folder nagrań z polskimi znakami, np.
      `C:\Users\<konto>\Videos\Nagrania ąćęłńóśźż`, ustaw jakość i długość bufora, zakończ.
- [ ] Kreator po angielsku: powtórz ze świeżą konfiguracją testową PlayTape.
- [ ] Wybierz jako folder plik (np. `C:\Windows\notepad.exe`) - kreator ma pokazać czytelny
      błąd i pozwolić wybrać ponownie, bez kończenia z wadliwą konfiguracją.
- [ ] Wybierz folder bez prawa zapisu (np. `C:\Windows\System32\config`) - jw.
- [ ] Po zakończeniu kreatora ekran Przechwytywanie pokazuje wybrany folder i stan bufora.
- [ ] Zamknij i uruchom ponownie - folder, jakość i długość bufora są zapamiętane.
- [ ] Sprawdź w ustawieniach OBS/PlayTape, że ścieżka wyjściowa silnika = wybrany folder.

## 3. Okno, zasobnik, autostart

- [ ] Przeciągnij okno za pasek tytułu i za wolną część nagłówka; sprawdź przyciski
      minimalizuj / maksymalizuj / przywróć / zamknij.
- [ ] Maksymalizacja względem paska zadań i przywrócenie; powtórz przy 100% i 125% skalowania.
- [ ] Zamknij do zasobnika i przywróć okno z ikony; sprawdź menu zasobnika.
- [ ] Włącz autostart (opt-in), wyloguj się i zaloguj ponownie - aplikacja startuje, ale nie
      wymusza okna na wierzchu. Wyłącz autostart - wpis znika.
- [ ] Sprawdź, że ukryte okno nie zużywa CPU w tle (Menedżer zadań, 1 minuta).
- [ ] W Ustawienia → Diagnostyka kliknij „Sprawdź aktualizacje”. Na wersji `0.20.0-alpha.1`
      ma pojawić się komunikat o wersji testowej i przycisk „Otwórz stronę wydań”, a **nie**
      „Masz najnowszą wersję”. Przycisk otwiera `https://github.com/9Erza/PlayTape/releases`.

## 4. Nagranie, powtórka, biblioteka

- [ ] Dodaj kontrolne źródło obrazu i dźwięku (np. okno testowe + mp3) albo użyj monitora.
- [ ] Nagraj ręcznie 10-20 s; plik pojawia się w wybranym folderze i w bibliotece.
- [ ] Ustaw bufor powtórki, zagraj 30 s, zapisz powtórkę skrótem; klip trafia do folderu
      i biblioteki, ma dźwięk i obraz.
- [ ] Odtwórz klip w PlayTape; sprawdź seek, pauzę i koniec.
- [ ] Zamknij i uruchom aplikację ponownie - biblioteka nadal pokazuje oba klipy.
- [ ] Na **innej niż CS2** grze (izolowane stanowisko/upoważniony tester) powtórz nagranie
      ręczne i powtórkę; zapisz grę, ustawienia graficzne i wynik. Do czasu wykonania: **NOT TESTED**.

## 5. Przycinanie i eksport 10/50 MB

- [ ] Otwórz klip, ustaw początek i koniec, zapisz osobny MP4.
- [ ] Odtwórz wynik w zewnętrznym odtwarzaczu (np. VLC/Windows Media Player), sprawdź obraz
      i synchronizację dźwięku.
- [ ] Wyeksportuj z presetem 10 MB; zmierz rozmiar pliku - musi być ≤ 10 MB (10 000 000 B
      albo limit pokazany w UI - zapisz, który).
- [ ] Wyeksportuj z presetem 50 MB; zmierz rozmiar - musi być ≤ 50 MB.
- [ ] Wymuś przekroczenie limitu (długi klip + 1 MB) - komunikat pokazuje wynik, limit
      i nadwyżkę, a poprzedni plik docelowy i oryginał pozostają nietknięte.
- [ ] Anuluj eksport w trakcie - brak pliku tymczasowego i brak fałszywego sukcesu.
- [ ] Niedostępny folder docelowy (np. odłączony dysk) - czytelny błąd, oryginał dostępny.
- [ ] Brak miejsca na osobnym, kontrolowanym woluminie testowym. Oczekiwany jest czytelny błąd
      oraz brak uszkodzonego wyniku.
- [ ] Utrata źródła w trakcie nagrania - aplikacja nie zawiesza się i pokazuje stan.

## 6. Upgrade i deinstalacja

- [ ] W testowym katalogu zainstaluj `PlayTape-Setup-0.19.0-m12-win-x64.exe`, utwórz nagranie,
      ustaw własny folder i eksport.
- [ ] Zainstaluj kandydata `0.20.0-alpha.1` na wierzch; sprawdź, że nagrania, ustawienia,
      folder eksportu i skróty zostały.
- [ ] Odinstaluj przez Ustawienia Windows → Aplikacje. Aplikacja i skróty znikają.
- [ ] Nagrania, eksporty i pliki użytkownika poza katalogiem PlayTape pozostają czytelne.
- [ ] Deinstalator nie dotyka katalogów Steam/CS2 ani plików GSI (sprawdź fikcyjne pliki-kontrolki
      w katalogu tymczasowym; bez uruchamiania gry).
- [ ] W osobnym środowisku sprawdź współistnienie z zainstalowanym OBS Studio (bez konfliktu
      skrótów, profili i hooków). Do czasu wykonania: **NOT TESTED**.

## 7. Pobranie, źródła i zaufanie (po decyzji właściciela)

- [ ] Link do wydania i instalatora działa w sesji bez logowania.
- [ ] Archiwum odpowiadających źródeł jest dostępne bez logowania, a jego SHA-256 i commit
      zgadzają się z `ALPHA_RELEASE_MATERIALS.md`.
- [ ] Podpisany instalator i `PlayTape.exe` mają oczekiwanego wydawcę; SHA-256 policzony
      po podpisaniu zgadza się z pobranym plikiem.
- [ ] README i notatki PL/EN linkują wyłącznie do istniejących plików i opisują faktyczny
      zakres alfy. Do czasu publikacji: **NOT TESTED**.

## 8. Arkusz wyników

| Obszar | Wynik | Data | System / GPU | Dowód (log, zrzut, plik) |
|---|---|---|---|---|
| Weryfikacja SHA i metadanych |  |  |  |  |
| Instalacja + kreator PL |  |  |  |  |
| Instalacja + kreator EN |  |  |  |  |
| Folder Unicode / błędne foldery |  |  |  |  |
| Okno, zasobnik, autostart |  |  |  |  |
| Komunikat aktualizacji alpha |  |  |  |  |
| Nagranie ręczne i powtórka |  |  |  |  |
| Biblioteka po restarcie |  |  |  |  |
| Eksport 10 MB / 50 MB |  |  |  |  |
| Odtwarzanie zewnętrzne |  |  |  |  |
| Anulowanie / błąd / brak miejsca |  |  |  |  |
| Upgrade z 0.19.0-m12 |  |  |  |  |
| Deinstalacja i dane użytkownika |  |  |  |  |
| Współistnienie z OBS |  |  |  |  |
| Gra inna niż CS2 |  |  |  |  |
| Podpis i pobranie publiczne |  |  |  |  |

**Logi:** Ustawienia → Diagnostyka → „Otwórz katalog logów”; do zgłoszenia dołącz wersję,
system, GPU i ostatni log. Nie dołączaj nagrań ani danych osobowych.

**Rekomendacja po wypełnieniu:** GO tylko wtedy, gdy wszystkie punkty obowiązkowe mają PASS
(albo właściciel świadomie zaakceptuje wyjątek jako znane ograniczenie). Każdy FAIL w instalacji,
starcie, nagraniu, eksporcie, deinstalacji lub dostępie do źródeł wstrzymuje publikację.
