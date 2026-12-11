# PlayTape 0.20.0-alpha.1 - dowody z kandydatów z 2026-11 (historia)

Aktualna lista odbioru: [ALPHA_ACCEPTANCE_CHECKLIST.md](ALPHA_ACCEPTANCE_CHECKLIST.md). Poniższe wyniki dotyczą starych pakietów, których nie ma już w `dist/`.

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
