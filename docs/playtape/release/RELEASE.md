# PlayTape 0.20.0-alpha.1 — wydanie

**Status:** przygotowane, **nieopublikowane**. Publikacja, tag, podpis, zmiana widoczności i płatne usługi wymagają
decyzji właściciela. Cel: jeden instalator Windows 11 x64 na bieżące konto, skrót w menu Start, nagrania lokalnie,
publikacja jako GitHub Prerelease po odbiorze.

[Odbiór w 15 minut](ALPHA_ACCEPTANCE_CHECKLIST.md) · [brakujące źródła zależności](DEPENDENCY_SOURCES.md) ·
[notki licencyjne paczki](THIRD_PARTY_NOTICES.md)

## Bramy i kolejność

| Etap | Zadanie | Kryterium |
| --- | --- | --- |
| 1 | Kandydat (REL-17) | Jeden sprawdzony commit, jeden instalator x64, źródła z tego samego commita, manifest SHA-256 |
| 2 | Odbiór właściciela | Lista w 15 minut; w grze innej niż CS2, integracja CS2 wyłączona |
| 3 | Sprzęt i regresje | Sprzętowe H.264 i drugi dostawca GPU; niesprawdzone konfiguracje w ograniczeniach |
| 4 | Źródła (REL-01) i podpis (REL-02) | Komplet źródeł zależności, podpisana aplikacja i instalator, przeliczone sumy |
| 5 | Publikacja po zatwierdzeniu | Tag `v0.20.0-alpha.1`, notatki PL/EN, pobranie bez logowania; potem README i erza.studio |

Build, testy syntetyczne i test na fizycznym Windows to osobne dowody. Zmiana kodu lub podpisu = nowe artefakty
i powtórka testów w obszarze zmiany. Błąd startu, utrata nagrania, niedziałający eksport albo brak źródeł wstrzymują
publikację. Testy agenta nie dotykają CS2 (procesów, plików, GSI) ani profilu i nagrań właściciela.

## Dotychczasowe dowody (starsze kandydaty, 2026-11; tych pakietów nie ma już w `dist/`)

- Instalacja, deinstalacja i aktualizacja `0.19.0-m12` → `0.20.0-alpha.1` na fizycznym Windows 11: **PASS**.
- Zainstalowany EXE: `--ui-tour` PL/EN, syntetyczne nagranie i powtórka (AV1 + AAC, RX 9070 XT), eksport 10/50 MB
  z widgetu z programowym enkoderem zapasowym: **PASS**.
- Zwykły start przez skrót, kreator, nagranie z gry, skrót globalny, NVIDIA i Intel: **NOT TESTED**.

## Po pierwszej alfie

1. Zgłoszenia o pierwszym uruchomieniu, zapisie klipów, audio i aktualizacji.
2. Pomiar wpływu bufora (frametime, CPU, RAM) przy 720p30 i 1080p60 na AMD, NVIDIA i Intel.
3. Stany błędów w Przechwytywaniu, Bibliotece i Edytorze; skalowanie 100% i 125%.
4. Beta po stabilnym odbiorze na kilku konfiguracjach.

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

## 3. Odpowiadające źródła

Repozytorium `9Erza/PlayTape` jest publiczne (potwierdzone przez właściciela 2026-12-11). Przy wydaniu obok instalatora:
tag `v0.20.0-alpha.1`, archiwum źródeł PlayTape i OBS z przypiętymi submodułami oraz spis źródeł i instrukcji dla
dystrybuowanych zależności. Przed publikacją sprawdzić linki bez logowania.

Archiwum zawiera przypięte submoduły. Źródła gotowych bibliotek dołącza `scripts/fetch-dependency-sources.ps1` (REL-01);
co jest dołączone, a co tylko opisane: [DEPENDENCY_SOURCES.md](DEPENDENCY_SOURCES.md).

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

- Notatki PL: [0.20.0-alpha.1_NOTES_PL.md](0.20.0-alpha.1_NOTES_PL.md)
- Notatki EN: [0.20.0-alpha.1_NOTES_EN.md](0.20.0-alpha.1_NOTES_EN.md)
- README: po otrzymaniu działającego URL podmienić główną akcję na instalator i dodać
  sekcję „Alpha download”; do tego czasu nie linkować nieistniejącego wydania.
- Błędy: GitHub Issues w `9Erza/PlayTape`; załączyć log z Ustawienia → Diagnostyka →
  „Otwórz katalog logów” i wersję.
- Wymagania: Windows 11 x64, GPU z aktualnym sterownikiem; sprzętowe kodowanie zależy od GPU.
- Alpha nie obiecuje zgodności z anti-cheatem ani pełnej macierzy gier; CS2 nie jest częścią
  testu odbioru.

## 7. Budowa kandydata i stan bramek

Z czystego `main`, z katalogu głównego repo. Wymaga zainstalowanego Inno Setup 6; `package-portable.ps1` przy
pierwszym przebiegu pobiera oficjalne archiwum OBS 33.0.1 (ok. 224 MB) po podpisane hooki.

```powershell
.\scripts\agent-check.ps1
.\scripts\fetch-dependency-sources.ps1
.\scripts\package-portable.ps1 -Version 0.20.0-alpha.1
.\scripts\build-installer.ps1 -Version 0.20.0-alpha.1
.\scripts\package-sources.ps1 -Version 0.20.0-alpha.1
.\scripts\verify-package.ps1 -Version 0.20.0-alpha.1 -NoInstall
.\scripts\release.ps1 -Version 0.20.0-alpha.1 -SkipBuild -NotesFile <notatki PL+EN>
.\scripts\release.ps1 -Version 0.20.0-alpha.1 -SkipBuild -NotesFile <notatki PL+EN> -Publish   # draft + porównanie każdego pliku z GitHubem
```

`verify-package.ps1` bez `-NoInstall` instaluje i odinstalowuje PlayTape na tym komputerze: tylko za zgodą
właściciela. `release.ps1` bez `-Publish` niczego nie wysyła. Z `-Publish` zawsze powstaje **draft**, a skrypt porównuje nazwę,
rozmiar i SHA-256 każdego załącznika z plikiem lokalnym; dopiero `-PublishNow` upublicznia zweryfikowany draft.
Nazwy sum: `SHA256SUMS-<wersja>.txt` (całe wydanie), `SHA256SUMS-dependency-sources.txt`, lokalnie
`SHA256SUMS-<wersja>-packages.txt`.

| Obszar | Stan |
|---|---|
| [#217](https://github.com/9Erza/PlayTape/pull/217): utrata nagrania na dysku bez Kosza | 🧪 Naprawione i zmergowane; **NOT TESTED** na pendrivie (`MANUAL_TEST_CHECKLIST.md`, QA-28a) |
| #199, #200, #201 (refaktor przechwytywania, bufora, dźwięku) | Zmergowane 2026-12-15 po teście w ETS2 (menu); mikrofon **NOT TESTED** |
| Pakiety z jednego commita | Zbudowane i zweryfikowane 2026-12-15 (`verify-package.ps1`: instalacja i odinstalowanie w katalogu tymczasowym) |
| Odbiór właściciela, gry, GPU Intel/NVIDIA | **NOT TESTED** |
| Źródła gotowych zależności (REL-01) | Skrypt pobiera archiwa, `release.ps1` dołącza; CEF: pisemna oferta ([`DEPENDENCY_SOURCES.md`](DEPENDENCY_SOURCES.md)) |
| Podpis (REL-02), tag, publikacja | **Niepodpisane**; nic nie opublikowano |
