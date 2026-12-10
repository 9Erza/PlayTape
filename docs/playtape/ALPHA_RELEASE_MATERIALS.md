# PlayTape 0.20.0-alpha.1 - materiały wydania

**Status:** przygotowane, **nieopublikowane**. Publikacja, tag i podpis wymagają decyzji właściciela.
**Wersja:** `0.20.0-alpha.1` (Windows 11 x64, GitHub Prerelease)
**Kandydat zainstalowany do odbioru:** REL-16, pakiet `dist/alpha-rel16-audit`.
**SHA-256 instalatora QA:** `a4332980c5d385165cee996bc450fe1eb57a861373904a90a8b4ac7197af0ce3`.
Pakiet zainstalowano na bieżącym koncie. Skrót menu Start, EXE, biblioteka
PlayTape i moduły wykrywania enkoderów zgadzają się ze stagingiem.
[Dowody i wcześniejsze kandydaty](release/ALPHA_ACCEPTANCE_CHECKLIST.md)

[Plan wydania i krótki odbiór właściciela](INITIAL_RELEASE_PLAN.md)

## 1. Co jest w paczce

Staging instalatora zawiera wyłącznie pliki
potrzebne do uruchomienia PlayTape:

- `bin/64bit/PlayTape.exe` - aplikacja (pełna wersja `0.20.0-alpha.1`),
- silnik OBS/libobs, `obs.dll`, `obs-frontend-api.dll`, moduły `core/*` i wymagane DLL,
- `bin/64bit/libobs-d3d11.dll`, `libobs-winrt.dll`, `libobs-opengl.dll` (grafika i przechwytywanie),
- `bin/64bit/ffmpeg.exe` i `bin/64bit/ffprobe.exe`,
- próbniki `obs-amf-test.exe`, `obs-nvenc-test.exe` i `obs-qsv-test.exe` w `bin/64bit`,
- Qt 6 Core/Gui/Widgets/Multimedia/MultimediaWidgets/Network/Svg/Xml,
- `bin/64bit/tls/qschannelbackend.dll` (HTTPS),
- podpisane hooki OBS 33.0.1 w `core/win-capture/data`,
- `LICENSE`, `AUTHORS`, `THIRD_PARTY_NOTICES.md`, `README.md`,
- `licenses/obs-deps/`, `licenses/qt6/`, `licenses/cef/` (teksty licencji zależności).

**Nie może zawierać:** `obs64.exe`/`obs32.exe` (launcher OBS), `config/`, `portable_mode.txt`,
`PlayTape.bat`, `*.pdb`, testów jednostkowych, logów ani zrzutów. Guardy są w
`scripts/package-portable.ps1`, `scripts/build-installer.ps1` i `scripts/verify-package.ps1`.

## 2. Wykaz licencji

| Komponent | Licencja | Wymaganie przy dystrybucji |
|---|---|---|
| PlayTape + OBS/libobs/frontend | GPL-2.0-or-later | Udostępnić odpowiadające źródła dokładnie tego builda; zachować `COPYING`, `AUTHORS`, nagłówki. |
| Qt 6 (DLL) | LGPL-3.0 / GPL-3.0 | Dołączyć tekst LGPL; zapewnić możliwość podmiany DLL (dynamiczne linkowanie) i wskazać źródła Qt. |
| FFmpeg (DLL + CLI) | GPL-3.0-or-later dla dołączonego buildu | FFmpeg n8.1.2, opcje --enable-gpl i --enable-version3. Tekst GPLv3 w paczce. Źródła i konfiguracja dokładnego buildu do potwierdzenia. [Dokumentacja FFmpeg](https://ffmpeg.org/doxygen/8.1/md_LICENSE.html) |
| x264 (`libx264-164.dll`) | GPL-2.0-or-later | Część buildu GPL; źródła i tekst licencji. |
| CEF | BSD-3-Clause i licencje komponentów | Pliki LICENSE.txt i CREDITS.html w paczce. |
| curl | curl license (MIT-like) | Dołączyć tekst licencji. |
| zlib | zlib license | Dołączyć tekst licencji. |
| Lua 5.1 | MIT | Dołączyć tekst licencji. |
| libdatachannel / librist / SRT / mbedTLS i pozostałe DLL | sprawdzić w `.deps` dla dokładnego builda | Dołączyć teksty/noty każdej biblioteki obecnej w stagingu. |
| Hooki OBS | GPL-2.0-or-later | Te same źródła OBS 33.0.1; zachować podpisy i atrybucję. |

> **Stan licencji:** staging zawiera `LICENSE`, `AUTHORS`, `THIRD_PARTY_NOTICES.md` oraz teksty
> licencji z `.deps` (obs-deps, Qt6, CEF). `verify-package.ps1` wymaga tych elementów. Przed
> publikacją właściciel powinien potwierdzić tabelę z dokładnym składem DLL w paczce.

## 3. Odpowiadające źródła - decyzja właściciela

Dwie dopuszczalne drogi:

1. **Publiczne repozytorium** `9Erza/PlayTape` po przeglądzie historii (najprostsze dla GPL;
   trzeba sprawdzić, czy historia nie zawiera danych poufnych).
2. **Osobny publiczny punkt źródeł** dla tagu `v0.20.0-alpha.1`: archiwum źródeł PlayTape i OBS
   z przypiętymi submodułami oraz materiały źródłowe i instrukcje dla dokładnych buildów
   dystrybuowanych zależności. Spis i odnośniki mają być dostępne obok instalatora.

Nowe archiwum PlayTape zawiera trzy bezpośrednie submoduły oraz jeden zagnieżdżony.
Stare archiwum w `dist/alpha-candidate` jest dowodem historycznym. Źródła i parametry
budowy gotowych zależności, w tym Qt, FFmpeg i CEF, wymagają osobnego sprawdzenia.

Rekomendacja: **2** na czas alfy, jeśli repo ma pozostać prywatne; przed publikacją sprawdzić
link bez logowania. decyzja: **DEC-REL-SRC** (właściciel).

## 4. Podpis i SHA-256

Podpisz `PlayTape.exe`, odtwórz staging z tego buildu, zbuduj instalator ze
świeżego stagingu i podpisz instalator. SHA-256 licz po podpisaniu.

```powershell
# Przykład; wskaż certyfikat i timestamp dopiero po decyzji o tożsamości wydawcy.
signtool sign /fd SHA256 /td SHA256 /tr http://timestamp.digicert.com /a `
  build_alpha\rundir\RelWithDebInfo\bin\64bit\PlayTape.exe
.\scripts\package-portable.ps1 -Version 0.20.0-alpha.1 -BuildDir build_alpha -OutDir dist/alpha-signed -StageOnly
.\scripts\build-installer.ps1 -Version 0.20.0-alpha.1 -OutDir dist/alpha-signed
signtool sign /fd SHA256 /td SHA256 /tr http://timestamp.digicert.com /a `
  dist\alpha-signed\PlayTape-Setup-0.20.0-alpha.1-win-x64.exe
Get-AuthenticodeSignature dist\alpha-signed\PlayTape-Setup-0.20.0-alpha.1-win-x64.exe |
  Format-List Status,SignerCertificate
Get-FileHash dist\alpha-signed\PlayTape-Setup-0.20.0-alpha.1-win-x64.exe -Algorithm SHA256
```

- Podpis komponentów OBS nie jest podpisem PlayTape; SmartScreen może nadal ostrzegać przy
  pierwszym wydaniu.
- Tożsamość wydawcy i certyfikat: **decyzja właściciela** (REL-02).
- `scripts/release.ps1` liczy SHA przed ewentualnym podpisem; po podpisaniu uruchom ponownie
  `-SkipBuild` albo wylicz SHA ręcznie i zaktualizuj manifest.

## 5. Aktualizacje alpha

- Obecny checker używa GitHub `releases/latest`, które **pomija prerelease** i odrzuca je także
  w parserze. Alpha nie będzie proponowana jako „najnowsza” stabilnym użytkownikom.
- Na wersji testowej (`-alpha`, `-m…`) aplikacja nie twierdzi już „masz najnowszą wersję”:
  pokazuje komunikat „wersja testowa… sprawdź stronę wydań” i przycisk otwierający
  `https://github.com/9Erza/PlayTape/releases`. Wersje stabilne zachowują stary komunikat.
- Dla testerów alfy podajemy bezpośredni link:
  `https://github.com/9Erza/PlayTape/releases/tag/v0.20.0-alpha.1`
  oraz plik `PlayTape-Setup-0.20.0-alpha.1-win-x64.exe`.
- Aplikacja pozostaje „powiadomienie + odnośnik”; nie pobiera ani nie instaluje automatycznie.
- Kanał stabilny nie może proponować prerelease. Jeśli w przyszłości dodamy kanał alpha,
  trzeba to pokryć testem parsera i UI.

## 6. Notatki i komunikacja

- Notatki PL: [release/0.20.0-alpha.1_NOTES_PL.md](release/0.20.0-alpha.1_NOTES_PL.md)
- Notatki EN: [release/0.20.0-alpha.1_NOTES_EN.md](release/0.20.0-alpha.1_NOTES_EN.md)
- README: po otrzymaniu działającego URL podmienić główną akcję na instalator i dodać
  sekcję „Alpha download”; do tego czasu nie linkować nieistniejącego wydania.
- Błędy: GitHub Issues w `9Erza/PlayTape`; załączyć log z Ustawienia → Diagnostyka →
  „Otwórz katalog logów” i wersję.
- Wymagania: Windows 11 x64, GPU z aktualnym sterownikiem; sprzętowe kodowanie zależy od GPU.
- Alpha nie obiecuje zgodności z anti-cheatem ani pełnej macierzy gier; CS2 nie jest częścią
  testu odbioru.

## 7. Stan bramek

| Obszar | Potwierdzone | Otwarte |
|---|---|---|
| Instalator | REL-16 zainstalowany, zweryfikowane pliki, skrót i detekcja enkoderów | Końcowy podpisany pakiet z zatwierdzonego commita |
| Kreator | Izolowany tour PL, AMD AMF AV1 i Lekka 720p30 | Zapis ustawień i ponowne uruchomienie w zwykłej sesji |
| Nagranie i eksport | Syntetyczne nagranie i powtórka AV1 na RX 9070 XT, oba presety MP4 w teście edytora | Skrót w grze innej niż CS2, eksport i odtwarzanie z zainstalowanej aplikacji |
| Źródła | Skrypt tworzy archiwum z przypiętymi submodułami | Źródła gotowych zależności, decyzja o hoście i weryfikacja pobrania |
| Podpis i publikacja | Notatki PL/EN i lokalne sumy QA | Certyfikat/tożsamość, podpis, tag i publiczne pobranie |

**Publikacja wstrzymana** do końcowego odbioru, decyzji źródłowej i podpisu.
[Pełna checklista](release/ALPHA_ACCEPTANCE_CHECKLIST.md)
