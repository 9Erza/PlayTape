# PlayTape 0.20.0-alpha.1 - materiały wydania

**Status:** przygotowane, **nieopublikowane**. Publikacja, tag i podpis wymagają decyzji właściciela.
**Wersja:** `0.20.0-alpha.1` (Windows 11 x64, GitHub Prerelease)
**Kandydat:** `5a6ff8848` (gałąź `agent/alpha-candidate`; REL-09 + REL-10/11/12 + REL-13)
**Instalator:** `PlayTape-Setup-0.20.0-alpha.1-win-x64.exe`, **148,00 MB**, SHA-256 `cc316d6af18f61625a9d46c7be940b53f72ddae8e16351f7f6e88523955f0e5a`
**Źródła:** `PlayTape-0.20.0-alpha.1-sources.zip` (commit `5a6ff8848`), SHA-256 `eac7dabba8d93f5be34443d0ad5ef877a591d3dca01ac3bb6102a662d2c70687`
**Plan i kryteria:** [INITIAL_RELEASE_PLAN.md](INITIAL_RELEASE_PLAN.md),
[OPENCODE_INITIAL_RELEASE.md](OPENCODE_INITIAL_RELEASE.md)

## 1. Co jest w paczce

Staging instalatora (`dist/staging`) zawiera wyłącznie pliki potrzebne do uruchomienia PlayTape:

- `bin/64bit/PlayTape.exe` - aplikacja (pełna wersja `0.20.0-alpha.1`),
- silnik OBS/libobs, `obs.dll`, `obs-frontend-api.dll`, moduły `core/*` i wymagane DLL,
- `bin/64bit/ffmpeg.exe` i `bin/64bit/ffprobe.exe`,
- Qt 6 Core/Gui/Widgets/Multimedia/MultimediaWidgets/Network/Svg/Xml,
- `bin/64bit/tls/qschannelbackend.dll` (HTTPS),
- podpisane hooki OBS 33.0.1 w `core/win-capture/data`,
- `LICENSE`, `AUTHORS`, `THIRD_PARTY_NOTICES.md`, `README.md`,
- `licenses/obs-deps/`, `licenses/qt6/`, `licenses/cef/` (teksty licencji zależności).

**Nie może zawierać:** `obs64.exe`/`obs32.exe` (launcher OBS), `config/`, `portable_mode.txt`,
`PlayTape.bat`, `*.pdb`, `*-test.exe`, logów ani zrzutów. Guardy są w
`scripts/package-portable.ps1`, `scripts/build-installer.ps1` i `scripts/verify-package.ps1`.

## 2. Wykaz licencji

| Komponent | Licencja | Wymaganie przy dystrybucji |
|---|---|---|
| PlayTape + OBS/libobs/frontend | GPL-2.0-or-later | Udostępnić odpowiadające źródła dokładnie tego builda; zachować `COPYING`, `AUTHORS`, nagłówki. |
| Qt 6 (DLL) | LGPL-3.0 / GPL-3.0 | Dołączyć tekst LGPL; zapewnić możliwość podmiany DLL (dynamiczne linkowanie) i wskazać źródła Qt. |
| FFmpeg (DLL + CLI) | LGPL-2.1-or-later; build z x264 jest GPL-2.0-or-later | Dołączyć licencję i wskazać źródła/konfigurację; nie dodawać zamkniętych modułów. |
| x264 (`libx264-164.dll`) | GPL-2.0-or-later | Część buildu GPL; źródła i tekst licencji. |
| CEF / `obs-browser` | BSD-3-Clause | Dołączyć notice copyright i tekst BSD. |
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
2. **Osobny publiczny punkt źródeł** dla tagu `v0.20.0-alpha.1`: archiwum źródeł PlayTape + OBS
   33.0.1 + skrypt pozyskania dokładnych wersji zależności z `.deps` (Qt/FFmpeg/CEF), linkowany
   z tej samej strony co instalator.

Rekomendacja: **2** na czas alfy, jeśli repo ma pozostać prywatne; przed publikacją sprawdzić
link bez logowania. decyzja: **DEC-REL-SRC** (właściciel).

## 4. Podpis i SHA-256

Kolejność: podpisz `PlayTape.exe`, podpisz instalator, dopiero potem licz SHA-256.

```powershell
# Przykład; wskaż certyfikat i timestamp dopiero po decyzji o tożsamości wydawcy.
signtool sign /fd SHA256 /td SHA256 /tr http://timestamp.digicert.com /a `
  build_alpha\rundir\RelWithDebInfo\bin\64bit\PlayTape.exe
signtool sign /fd SHA256 /td SHA256 /tr http://timestamp.digicert.com /a `
  dist\PlayTape-Setup-0.20.0-alpha.1-win-x64.exe
Get-AuthenticodeSignature dist\PlayTape-Setup-0.20.0-alpha.1-win-x64.exe |
  Format-List Status,SignerCertificate
Get-FileHash dist\PlayTape-Setup-0.20.0-alpha.1-win-x64.exe -Algorithm SHA256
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

## 7. Bramki i blokady

| Obszar | Stan | Następne działanie |
|---|---|---|
| REL-09 instalator-only, staging, guardy | **PASS lokalnie** (build, staging, statyczna weryfikacja, 8 guardów; Qt Multimedia dołączone; teksty licencji w paczce) | pełna instalacja na czystym Windows 11 x64 w VM |
| REL-10 kreator/folder | kod + testy lokalne **PASS** | kreator PL/EN na czystym koncie, Unicode, ponowny start |
| REL-11 eksport 10/50 MB | kod + test syntetyczny **PASS** | rzeczywiste 10/50 MB z instalacji, odtwarzanie zewnętrzne |
| REL-12 granice instalatora/GSI | kod + statyczny guard **PASS** | instalacja/deinstalacja i współistnienie z OBS w VM; anti-cheat tylko z uprawnionym testerem |
| REL-13 aktualizacje alpha | kod + testy logiczne **PASS** (wersja testowa nie twierdzi już „masz najnowszą”) | komunikat na zainstalowanym kandydacie w VM |
| REL-01 źródła | archiwum + manifest + SHA-256 z commita `5a6ff8848` przygotowane | decyzja właściciela o publicznym repo/punkcie źródeł |
| REL-02 podpis | instrukcja przygotowana | certyfikat/tożsamość wydawcy |
| REL-13 publikacja | notatki PL/EN i checklista odbioru przygotowane | tag, GitHub Prerelease i URL po decyzji właściciela |

**Checklista odbioru:** [ALPHA_ACCEPTANCE_CHECKLIST.md](release/ALPHA_ACCEPTANCE_CHECKLIST.md) -
środowisko, kroki, dowody i arkusz wyników dla czystego Windows 11 x64.

**Znalezione i naprawione w trakcie odbioru:** świeży build nie zawierał `Qt6Multimedia.dll`
wymaganego przez `playtape-core.dll` (CMake kopiuje teraz Qt Multimedia/MultimediaWidgets,
a weryfikator tego pilnuje); staging nie zawierał tekstów licencji zależności (teraz
`THIRD_PARTY_NOTICES.md` + `licenses/obs-deps`, `licenses/qt6`, `licenses/cef`, sprawdzane
przez `verify-package.ps1`).

**GO/NO-GO:** **NO-GO na publikację** - brak odbioru instalatora na czystym Windows, brak
podpisu i brak publicznego dostępu do odpowiadających źródeł. Sam kandydat jest **gotowy do
odbioru** (build, staging, instalator, źródła i materiały). Publiczny tag/release wymaga
decyzji właściciela; po wykonaniu checklisty i zamknięciu REL-01/REL-02 można wydać decyzję GO.
