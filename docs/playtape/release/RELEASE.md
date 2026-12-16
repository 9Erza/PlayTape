# PlayTape 0.20.0-alpha.3 — wydanie

**Wydanie:** jeden załącznik, instalator Windows 11 x64 na bieżące konto (decyzja właściciela 2026-12-16; bez ZIP-a
przenośnego i plików ze źródłami), jako GitHub Prerelease. Publikacja, tag, podpis i płatne usługi wymagają decyzji
właściciela.

[Notatki (EN + PL)](0.20.0-alpha.3_NOTES.md) · [Odbiór w 15 minut](ALPHA_ACCEPTANCE_CHECKLIST.md) · [źródła zależności](DEPENDENCY_SOURCES.md) ·
[notki licencyjne paczki](THIRD_PARTY_NOTICES.md)

## Po pierwszej alfie

1. Zgłoszenia o pierwszym uruchomieniu, zapisie klipów, audio i aktualizacji.
2. Pomiar wpływu bufora (frametime, CPU, RAM) przy 720p30 i 1080p60 na AMD, NVIDIA i Intel.
3. Stany błędów w Przechwytywaniu, Bibliotece i Edytorze; skalowanie 100% i 125%.
4. Beta po stabilnym odbiorze na kilku konfiguracjach.

## 1. Co jest w paczce

Staging instalatora zawiera wyłącznie pliki
potrzebne do uruchomienia PlayTape:

- `bin/64bit/PlayTape.exe` - aplikacja (pełna wersja `0.20.0-alpha.3`),
- silnik OBS/libobs, `obs.dll`, `obs-frontend-api.dll`, moduły `core/*` i wymagane DLL,
- `bin/64bit/libobs-d3d11.dll`, `libobs-winrt.dll`, `libobs-opengl.dll` (grafika i przechwytywanie),
- `bin/64bit/ffmpeg.exe` i `bin/64bit/ffprobe.exe`,
- próbniki `obs-amf-test.exe`, `obs-nvenc-test.exe` i `obs-qsv-test.exe` w `bin/64bit`,
- Qt 6 Core/Gui/Widgets/Multimedia/MultimediaWidgets/Network/Svg/Xml,
- `bin/64bit/tls/qschannelbackend.dll` (HTTPS),
- `LICENSE`, `AUTHORS`, `THIRD_PARTY_NOTICES.md`, `README.md`,
- `licenses/obs-deps/`, `licenses/qt6/`, `licenses/cef/` (teksty licencji zależności).

**Nie może zawierać:** plików Game Capture ani niczego, co wstrzykuje (`scripts/check_injection.py`), `obs64.exe`/`obs32.exe` (launcher OBS), `config/`, `portable_mode.txt`,
`PlayTape.bat`, `*.pdb`, testów jednostkowych, logów ani zrzutów. Guardy są w
`scripts/package-portable.ps1`, `scripts/build-installer.ps1` i `scripts/verify-package.ps1`.

## 2. Wykaz licencji

Zweryfikowany wykaz składników, wymagań i otwartych punktów jest w [`../LICENSING.md`](../LICENSING.md) (sekcja 3),
jedyne miejsce tych faktów. `verify-package.ps1` wymaga w stagingu i instalacji: `LICENSE`, `AUTHORS`,
`THIRD_PARTY_NOTICES.md`, tekstów z `licenses/` (obs-deps, Qt, CEF, `playtape/`).

## 3. Odpowiadające źródła

Opis wydania na GitHubie linkuje do dokładnych wersji źródeł: tag PlayTape, commity trzech submodułów, adresy z
[`dependency-sources.json`](dependency-sources.json), CEF i Chromium (GPL-3 §6d: źródła mogą leżeć na innym serwerze,
jeśli obok binariów jest jasne wskazanie). Przed publikacją sprawdzić każdy link bez logowania; martwy link trzeba
zastąpić własną kopią. To opis faktów, nie porada prawna.

## 4. Podpis i SHA-256

Podpisz `PlayTape.exe`, odtwórz staging z tego buildu, zbuduj instalator ze
świeżego stagingu i podpisz instalator. SHA-256 licz po podpisaniu.

```powershell
# Przykład; wskaż certyfikat i timestamp dopiero po decyzji o tożsamości wydawcy.
signtool sign /fd SHA256 /td SHA256 /tr http://timestamp.digicert.com /a `
  build_alpha\rundir\RelWithDebInfo\bin\64bit\PlayTape.exe
.\scripts\package-portable.ps1 -Version 0.20.0-alpha.3 -BuildDir build_alpha -OutDir dist/alpha-signed -StageOnly
.\scripts\build-installer.ps1 -Version 0.20.0-alpha.3 -OutDir dist/alpha-signed
signtool sign /fd SHA256 /td SHA256 /tr http://timestamp.digicert.com /a `
  dist\alpha-signed\PlayTape-Setup-0.20.0-alpha.3-win-x64.exe
Get-AuthenticodeSignature dist\alpha-signed\PlayTape-Setup-0.20.0-alpha.3-win-x64.exe |
  Format-List Status,SignerCertificate
Get-FileHash dist\alpha-signed\PlayTape-Setup-0.20.0-alpha.3-win-x64.exe -Algorithm SHA256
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
  `https://github.com/9Erza/PlayTape/releases/tag/v0.20.0-alpha.3`
  oraz plik `PlayTape-Setup-0.20.0-alpha.3-win-x64.exe`.
- Aplikacja pozostaje „powiadomienie + odnośnik”; nie pobiera ani nie instaluje automatycznie.
- Kanał stabilny nie może proponować prerelease. Jeśli w przyszłości dodamy kanał alpha,
  trzeba to pokryć testem parsera i UI.

## 6. Publikacja

Z czystego, scalonego `main`; wymaga Inno Setup 6. `verify-package.ps1` bez `-NoInstall` instaluje i odinstalowuje
PlayTape na tym komputerze: tylko za zgodą właściciela.

```powershell
.\scripts\agent-check.ps1
.\scripts\package-portable.ps1 -Version 0.20.0-alpha.3 -StageOnly
.\scripts\build-installer.ps1 -Version 0.20.0-alpha.3
.\scripts\verify-package.ps1 -Version 0.20.0-alpha.3 -InstallerOnly
gh release create v0.20.0-alpha.3 dist\PlayTape-Setup-0.20.0-alpha.3-win-x64.exe --repo 9Erza/PlayTape --target main --prerelease --draft --title "PlayTape 0.20.0-alpha.3" --notes-file <notatki + SHA-256>
gh release edit v0.20.0-alpha.3 --repo 9Erza/PlayTape --draft=false
```

`scripts/release.ps1 -Publish` dołącza też ZIP i źródła, więc dla wydania z jednym plikiem go nie używamy.
Błędy: GitHub Issues w `9Erza/PlayTape`, z logiem z Ustawienia → Diagnostyka i wersją.
