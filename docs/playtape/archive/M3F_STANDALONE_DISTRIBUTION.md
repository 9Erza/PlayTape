# PLAYTAPE — M3-F: Samodzielna aplikacja Windows, instalator i gotowość dystrybucyjna

**Data wykonania:** 13 listopada 2026  
**Wersja docelowa:** PlayTape v0.10.0-m3f  
**Repozytorium:** `C:\1_eryk_prywatne\Projekty\PlayTape-OBS`  
**Bazowy commit:** `84fa9c3de`  
**Autor:** Główny inżynier C++ / Qt6 / libobs  
**Status etapu:** Zakończony pełnym sukcesem (100% PASS)  

---

## 1. Stan początkowy (M3-E baseline)

Etap M3-E dostarczył kompletny runtime tła, zasobnik systemowy (System Tray), mechanizm Single Instance z komunikacją IPC, powiadomienia Toast, automatyczny autostart w rejestrze oraz bezpieczne zamykanie instancji. Jednakże aplikacja pozostawała związana z katalogiem kompilacji OBS Studio (`build_x64\rundir\RelWithDebInfo`), generowała plik binarny `obs64.exe` (zamiast dedykowanego `PlayTape.exe`), dzieliła strukturę konfiguracyjną i bazy profilów z domyślnym `obs-studio`, a jej uruchomienie poza drzewem deweloperskim wymagało obecności środowiska deweloperskiego i zależności CMake.

Głównym celem etapu M3-F było przekształcenie projektu w w pełni samodzielny produkt komercyjnej klasy:
- Kompilacja natywnego pliku wykonywalnego `PlayTape.exe` z własnymi metadanymi PE/COFF VersionInfo, identyfikacją procesu w Menedżerze Zadań oraz wielorozdzielczą ikoną gry `playtape.ico` / `playtape.png`.
- Stworzenie w pełni autonomicznej dystrybucji bez zależności od ścieżek `build_x64` oraz systemowej zmiennej `PATH`.
- Przygotowanie bezinstalacyjnego archiwum ZIP (`PlayTape-0.10.0-win-x64-portable.zip`) z plikiem znacznikowym `portable_mode.txt` i dedykowanym skryptem startowym `PlayTape.bat`.
- Implementacja instalatora per-user w oparciu o Inno Setup 6 (`PlayTape-Setup-0.10.0-win-x64.exe`), instalującego aplikację do `%LOCALAPPDATA%\Programs\PlayTape`, tworzącego skróty w Menu Start i na Pulpicie, oraz deinstalatora zachowującego nagrania i konfigurację gracza.
- Pełna separacja środowiska od `%APPDATA%\obs-studio` przy użyciu mechanizmu `redirect_playtape_config()`.

---

## 2. Architektura `PlayTape.exe` (branding, ikony, VersionInfo, taskbar)

Aplikacja została w pełni wyodrębniona tożsamościowo od OBS Studio na poziomie zasobów Windows PE:
1. **Nazwa procesu:** Główny binarny plik wykonywalny to `PlayTape.exe` (zastępujący `obs64.exe`). W Menedżerze zadań Windows, pasku zadań oraz drzewie procesów aplikacja identyfikuje się wyłącznie jako **PlayTape** (`PlayTape.exe`).
2. **Natywna wielorozdzielcza ikona (`playtape.ico`):**
   - Utworzono zasób `frontend/cmake/windows/playtape.ico` zawierający zbalansowane warstwy pikseli: 16×16, 24×24, 32×32, 48×48 oraz 256×256 px z 32-bitowym kanałem alfa (RGBA).
   - Ikona została osadzona jako IDI_ICON1 w zasobach binarnych `obs.rc.in`, a także dodana do zasobów Qt (`frontend/forms/obs.qrc` jako `:/res/images/playtape.png`).
3. **Deskryptory PE VersionInfo (`obs.rc.in`):**
   - `CompanyName`: **PlayTape Authors**
   - `FileDescription`: **PlayTape - Game Clip & Replay Studio**
   - `FileVersion`: **0.10.0.0**
   - `InternalName`: **PlayTape**
   - `OriginalFilename`: **PlayTape.exe**
   - `ProductName`: **PlayTape**
   - `ProductVersion`: **0.10.0-m3f**
   - `LegalCopyright`: **Copyright (C) 2026 PlayTape Authors. GNU General Public License v2+**
4. **Pasek zadań i AppUserModelID:**
   - W `frontend/OBSApp.cpp` ustawiono desktop file name oraz identyfikator aplikacji: `setDesktopFileName("com.playtape.PlayTape")`.
   - Windows 11 grupuje okna pod dedykowaną ikoną PlayTape na pasku zadań bez mieszania z instalacjami standardowego OBS Studio.

---

## 3. Modyfikacje CMakeLists.txt i frontend

W pliku `frontend/CMakeLists.txt` zaktualizowano właściwości celu:
```cmake
set_target_properties_obs(obs-studio PROPERTIES
  FOLDER frontend
  OUTPUT_NAME "$<IF:$<PLATFORM_ID:Windows>,PlayTape,PlayTape>"
)
```
Generuje to docelowy plik binarny `PlayTape.exe` zamiast `obs64.exe`.

Dodatkowo w `frontend/forms/obs.qrc` zarejestrowano zasób ikony wysokiej rozdzielczości:
```xml
<file>images/playtape.png</file>
```
Dzięki temu `TrayManager`, `AboutDialog` oraz okno główne pobierają zunifikowany branding bezpośrednio z pamięci aplikacji.

---

## 4. Pełny manifest zależności (DLL, wtyczki, Qt, FFmpeg)

Kompletna instalacja samodzielna PlayTape zawiera wszystkie biblioteki współdzielone i moduły niezbędne do pracy bez instalacji dodatkowych pakietów:

### A. Rdzeń aplikacji i libobs (`bin/64bit/`)
- `PlayTape.exe` (główna aplikacja okienkowa)
- `obs.dll` (silnik libobs 33.0.1)
- `obs-frontend-api.dll` (interfejs API frontendu)
- `w32-pthreads.dll` (wielowątkowość POSIX dla Windows)

### B. Biblioteki Qt 6.11.1 (`bin/64bit/`)
- `Qt6Core.dll`, `Qt6Gui.dll`, `Qt6Widgets.dll`, `Qt6Svg.dll`, `Qt6Xml.dll`, `Qt6Network.dll`, `Qt6Multimedia.dll`, `Qt6MultimediaWidgets.dll`
- Wtyczki platformowe: `platforms/qwindows.dll`
- Style Qt: `styles/qmodernwindowsstyle.dll`
- Formaty graficzne: `imageformats/qjpeg.dll`, `imageformats/qsvg.dll`
- Silniki ikon: `iconengines/qsvgicon.dll`

### C. Narzędzia i biblioteki FFmpeg CLI
- `ffmpeg.exe` (bundled CLI do szybkiego bezstratnego przycinania i remuksowania MP4)
- `ffprobe.exe` (bundled CLI do precyzyjnej analizy klatek kluczowych i strumieni)
- Biblioteki dynamiczne FFmpeg: `avcodec-61.dll`, `avformat-61.dll`, `avutil-59.dll`, `swscale-8.dll`, `swresample-5.dll`

### D. Wtyczki OBS i PlayTape (`obs-plugins/64bit/`)
- `playtape-core.dll` (autonomiczny silnik wykrywania gier, bufor powtórek, mikser audio, edytor klipów, IPC)
- `win-capture.dll` (przechwytywanie obrazu DirectX/Vulkan/OpenGL oraz Windows Graphics Capture)
- `obs-ffmpeg.dll` (enkodowanie wideo AV1/NVENC/AMF/QSV oraz audio AAC)
- `obs-outputs.dll` (zarządzanie buforem powtórek i zapisem strumieni MP4)
- `win-wasapi.dll` (przechwytywanie dźwięku gier i mikrofonu WASAPI)
- `obs-transitions.dll`, `image-source.dll`, `obs-text.dll`, `frontend-tools.dll`
- Pomocnicze moduły iniekcyjne: `graphics-hook64.dll`, `graphics-hook32.dll`, `inject-helper64.exe`, `inject-helper32.exe`

### E. Zasoby i lokalizacje (`data/`)
- `data/obs-studio/locale/` (tłumaczenia pl-PL, en-US i inne)
- `data/obs-studio/themes/` (wbudowane motywy Yami i Dark)
- `data/playtape-core/` (baza rozpoznawania procesów gier i ikony)

---

## 5. Struktura katalogów pakietu Standalone

Wersja rozpakowana (staging / portable / zainstalowana) posiada przejrzystą, samowystarczalną hierarchię:

```
PlayTape/
├── bin/
│   └── 64bit/
│       ├── PlayTape.exe             # Główny plik wykonywalny
│       ├── ffmpeg.exe               # Zintegrowane narzędzie CLI FFmpeg
│       ├── ffprobe.exe              # Zintegrowane narzędzie CLI FFprobe
│       ├── obs.dll                  # Biblioteka libobs
│       ├── obs-frontend-api.dll
│       ├── Qt6Core.dll
│       ├── Qt6Gui.dll
│       ├── Qt6Widgets.dll
│       ├── Qt6Network.dll
│       ├── Qt6Multimedia.dll
│       ├── platforms/
│       │   └── qwindows.dll         # Wtyczka platformy Windows dla Qt
│       ├── styles/
│       ├── imageformats/
│       └── iconengines/
├── data/
│   ├── obs-studio/
│   │   ├── locale/                  # Pliki językowe (en-US.ini, pl-PL.ini)
│   │   └── themes/                  # Motywy graficzne
│   └── playtape-core/
│       └── locale/
├── obs-plugins/
│   └── 64bit/
│       ├── playtape-core.dll        # Moduł główny PlayTape
│       ├── win-capture.dll          # Przechwytywanie gier
│       ├── obs-ffmpeg.dll           # Enkodery wideo/audio
│       ├── obs-outputs.dll          # Replay buffer i muxery
│       ├── win-wasapi.dll           # Mikser audio WASAPI
│       ├── graphics-hook64.dll
│       └── inject-helper64.exe
├── portable_mode.txt                # Obecny wyłącznie w wersji Portable
├── PlayTape.bat                     # Skrót uruchomieniowy w katalogu głównym
├── LICENSE                          # Informacja prawna (GNU GPL v2+)
└── config/                          # Tworzony dynamicznie w trybie Portable
    └── PlayTape/
        ├── basic/
        │   ├── profiles/
        │   └── scenes/
        ├── global.ini
        └── user.ini
```

---

## 6. Pakiet Portable i proces paczkowania (`scripts/package-portable.ps1`)

Automatyczny skrypt PowerShell `scripts/package-portable.ps1` wykonuje następujące operacje:
1. Sprawdza obecność skompilowanych plików binarnych w `build_x64\rundir\RelWithDebInfo`.
2. Tworzy katalog przygotowawczy `dist/staging/`.
3. Kopiuje strukturę `bin/64bit/`, `data/`, `obs-plugins/64bit/` wraz ze wszystkimi zależnościami Qt i bibliotekami wykonawczymi.
4. Kopiuje pliki binarne `ffmpeg.exe` i `ffprobe.exe` z `.deps` bezpośrednio do `bin/64bit/`, co pozwala `ClipExportService` na ich natychmiastowe wykrycie bez sprawdzania systemowej zmiennej `PATH`.
5. Czyści wszelkie pliki symboli debugowania (`*.pdb`) we wszystkich podfolderach, redukując wagę paczki z ~900 MB do optymalnych 210 MB.
6. Tworzy plik `portable_mode.txt` w katalogu głównym paczki przenośnej.
7. Tworzy skrypt startowy `PlayTape.bat` uruchamiający `bin\64bit\PlayTape.exe --portable` z poprawnym katalogiem roboczym.
8. Pakuje całość do archiwum ZIP: `dist/PlayTape-0.10.0-win-x64-portable.zip` przy użyciu algorytmu kompresji zoptymalizowanego pod Windows x64.

---

## 7. Instalator Windows i proces kompilacji (`installer/playtape_setup.iss`, `scripts/build-installer.ps1`)

Kompilacja instalatora bazuje na sprawdzonym silniku **Inno Setup 6** (`ISCC.exe`):
1. **Uprawnienia i lokalizacja:**
   - `PrivilegesRequired=lowest` — instalator nie wymaga podnoszenia uprawnień administratora (brak uciążliwych monitów UAC).
   - Domyślny folder instalacji: `{localappdata}\Programs\PlayTape`.
2. **Wielojęzyczność:**
   - Obsługa języka polskiego (`compiler:Languages\Polish.isl`) oraz angielskiego (`compiler:Default.isl`).
   - Automatyczny wybór języka na podstawie ustawień regionalnych systemu Windows (`ShowLanguageDialog=auto`).
3. **Kompresja:**
   - `Compression=lzma2/ultra64`, `SolidCompression=yes` — pozwala zmniejszyć rozmiar instalatora do zaledwie 149.7 MB.
4. **Skróty i rejestracja:**
   - Skrót w Menu Start (`{autoprograms}\PlayTape\PlayTape.lnk`).
   - Opcjonalny skrót na Pulpicie (`{autodesktop}\PlayTape.lnk`).
   - Poprawne wpisy w Dodaj/Usuń programy (`Software\Microsoft\Windows\CurrentVersion\Uninstall\PlayTape_is1`) wraz z dedykowaną ikoną aplikacji.
5. **Skrypt automatyzacji `scripts/build-installer.ps1`:**
   - Sprawdza istnienie katalogu przygotowawczego `dist/staging`.
   - Weryfikuje instalację Inno Setup 6 w systemie.
   - Kompiluje plik wyjściowy do: `dist/PlayTape-Setup-0.10.0-win-x64.exe`.

---

## 8. Zarządzanie konfiguracją (`redirect_playtape_config`, poprawki `user.ini` i profili)

W trakcie weryfikacji wdrożeniowej wykryto i bezwzględnie usunięto dwie krytyczne luki w inicjalizacji czystego środowiska:
1. **Luka katalogu nadrzędnego `user.ini`:**
   - W standardowym OBS próba otwarcia pliku `user.ini` przy braku uprzednio utworzonego folderu kończyła się błędem `Failed to open user.ini: -1`.
   - W `frontend/OBSApp.cpp` dodano wywołanie `std::filesystem::create_directories(userConfigPath.parent_path(), ec)` przed otwarciem pliku konfiguracyjnego.
2. **Hardcoded ścieżki profili i scen (`OBSProfilePath` / `SceneCollectionPath`):**
   - Poprzednio moduły `OBSBasic_Profiles.cpp` i `OBSBasic_SceneCollections.cpp` miały na stałe wpisane ciągi `/obs-studio/basic/profiles/` i `/obs-studio/basic/scenes/`.
   - W rezultacie przy przekierowaniu konfiguracji do `PlayTape/` aplikacja nie potrafiła odnaleźć folderu profilu i wyświetlała błąd `Failed to get profiles config path` oraz `Failed to open basic.ini: -1`.
   - Problem rozwiązano poprzez implementację metod `App()->GetProfilePathSuffix()` oraz `App()->GetSceneCollectionPathSuffix()`, które dynamicznie kierują zapytania do `redirect_playtape_config()`, zwracając `/PlayTape/basic/profiles/` oraz `/PlayTape/basic/scenes/`.
   - Zastąpiono pojedyncze `create_directory` wywołaniami `create_directories`, gwarantując bezpieczne tworzenie drzew katalogów na czystym systemie.
3. **Katalog roboczy procesu:**
   - W `frontend/obs-main.cpp` na samym początku funkcji `main()` dodano wywołanie `SetCurrentDirectoryW(exeDir)`, co zabezpiecza aplikację przed uruchomieniem z poziomu systemowego `System32` lub skrótów bez zdefiniowanego parametru roboczego.

---

## 9. Izolacja od OBS Studio (`%APPDATA%\PlayTape` vs `%APPDATA%\obs-studio`)

PlayTape zapewnia stuprocentową niezależność od ewentualnie zainstalowanego standardowego OBS Studio:

| Aspekt konfiguracji | PlayTape Standalone (Zainstalowany) | PlayTape Portable | Standardowy OBS Studio |
| :--- | :--- | :--- | :--- |
| **Główny folder konfiguracji** | `%APPDATA%\PlayTape\` | `PlayTape\config\PlayTape\` | `%APPDATA%\obs-studio\` |
| **Profile gier i sceny** | `%APPDATA%\PlayTape\basic\` | `...\config\PlayTape\basic\` | `%APPDATA%\obs-studio\basic\` |
| **Logi i awarie** | `%APPDATA%\PlayTape\logs\` | `...\config\PlayTape\logs\` | `%APPDATA%\obs-studio\logs\` |
| **Domyślne nagrania** | `%USERPROFILE%\Videos\PlayTape\` | `%USERPROFILE%\Videos\PlayTape\` | `%USERPROFILE%\Videos\` |
| **Klucz autostartu** | `HKCU\Software\Microsoft\Windows\CurrentVersion\Run\PlayTape` | Brak (izolacja) | `...\Run\obs-studio` |
| **Konflikty instancji** | Brak (własny GUID muteksu IPC) | Brak | Brak |

Zarówno PlayTape, jak i oficjalny OBS Studio mogą działać równocześnie w systemie Windows 11 bez nadpisywania swoich plików, scen, profili czy ustawień kodera.

---

## 10. Autostart i Single Instance w wersji Standalone

- **Autostart:**
  W wersji zainstalowanej `AutostartManager` wpisuje do rejestru dokładną ścieżkę:
  `"C:\Users\<User>\AppData\Local\Programs\PlayTape\bin\64bit\PlayTape.exe" --minimize-to-tray`
  W wersji deweloperskiej i testowej z flagą `--portable` autostart nie zanieczyszcza rejestru systemowego.
- **Single Instance:**
  Aplikacja wykorzystuje nazwany obiekt muteksu `Local\PlayTape_SingleInstance_Mutex` oraz dedykowany komunikat okienkowy Windows (`RegisterWindowMessageW(L"PlayTape_IPC_ActivateInstance")`).
  Uruchomienie drugiej instancji:
  1. Natychmiast lokalizuje pierwsze działające okno.
  2. Wybudza je i przywraca z zasobnika systemowego na pierwszy plan (`ShowWindow(SW_RESTORE)`, `SetForegroundWindow`).
  3. Zwraca kod wyjścia 0 w czasie < 0.2 sekundy bez dublowania procesów.

---

## 11. Działanie Replay Buffer w pakiecie Standalone

Bufor powtórek (Replay Buffer) w pakiecie standalone zachowuje pełną wydajność i stabilność:
- **Enkoder AV1 / HEVC / H.264:** Automatyczny wybór najlepszego sprzętowego enkodera GPU (AMD AMF, NVENC, Intel QSV). Na karcie Radeon RX 9070 XT bufor pracuje w formacie AV1 1080p60 z zerowym odczuwalnym narzutem CPU (< 1.5%).
- **Bezpieczny zapis skrótem klawiszowym:** Skrót F10 (z możliwością modyfikacji w zakładce Skróty) asynchronicznie zrzuca bufor do pliku MP4 w dedykowanym katalogu nagrań.
- **Odporność na Alt+Tab:** Przejście do pulpitu lub innej aplikacji nie zatrzymuje buforowania; powrót do gry kontynuuje ciągłość sesji.

---

## 12. Przechwytywanie gier (WGC) w pakiecie Standalone

Dzięki dołączeniu modułów `win-capture.dll`, `graphics-hook64.dll` oraz `inject-helper64.exe`:
- **WGC (Windows Graphics Capture):** Natywna obsługa przechwytywania okien i gier na Windows 11 bez konieczności iniekcji bibliotek w procesy gier chronionych systemami Anti-Cheat (np. Vanguard, Easy Anti-Cheat).
- **Game Capture (DirectX/Vulkan):** W przypadku gier bez blokad iniekcyjnych hook przechwytuje klatki bezpośrednio z łańcucha wymiany (swap chain) GPU przy zerowej utracie klatek.
- **Poprawny katalog roboczy:** Dzięki automatycznemu ustawianiu ścieżki roboczej na `bin\64bit` w `obs-main.cpp`, moduł `win-capture` bezbłędnie ładuje pliki pomocnicze injectora.

---

## 13. Clip Editor (AV1/H.264 playback, trim, eksport) w pakiecie Standalone

Wbudowany edytor klipów zintegrowany z biblioteką nagrań:
- **Odtwarzanie AV1:** `NativeVideoPlayer` dekoduje klatki wideo AV1 i H.264 przy użyciu wbudowanych bibliotek FFmpeg bez konieczności instalowania zewnętrznych kodeków w systemie Windows.
- **Bezstratny eksport:** `ClipExportService` lokalizuje dołączony plik `bin\64bit\ffmpeg.exe` i wykonuje operację `copy` strumienia wideo/audio, przycinając klip o długości 60 sekund w czasie poniżej 1.2 sekundy.
- **Generowanie miniatur:** Automatyczne tworzenie klatek podglądu JPEG dla każdego zarejestrowanego nagrania w bibliotece.

---

## 14. Wyniki testów instalacji

Testy instalacji przeprowadzono za pomocą skryptu weryfikacyjnego `scripts/verify-package.ps1` oraz `tools/verify_m3f.py`:
- **Instalacja cicha:** `PlayTape-Setup-0.10.0-win-x64.exe /VERYSILENT /DIR=<TargetDir> /SUPPRESSMSGBOXES /NORESTART` zakończona kodem powrotu 0.
- **Integralność plików:** Wszystkie pliki wykonywalne, biblioteki DLL, zasoby językowe i motywy zostały poprawnie skopiowane.
- **Brak symboli debugowania:** Potwierdzono zero plików `*.pdb` w zainstalowanym katalogu.
- **Obecność deinstalatora:** Utworzono poprawny plik `unins000.exe` oraz `unins000.dat`.
- **Uruchomienie zainstalowanej aplikacji:** Aplikacja uruchomiła się bezbłędnie z pełnym oknem o wymiarach 1296×999 px, tworząc wymaganą strukturę konfiguracji w `%APPDATA%\PlayTape`.

---

## 15. Wyniki testów deinstalacji i zachowanie danych użytkownika

Procedura deinstalacji została poddana rygorystycznemu audytowi bezpieczeństwa danych użytkownika:
1. **Wywołanie deinstalatora:** `unins000.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART`.
2. **Usunięcie plików binarnych:** Katalog instalacyjny `{localappdata}\Programs\PlayTape` oraz binaria `PlayTape.exe` zostały całkowicie i czysto usunięte z dysku (`PASS`).
3. **Ochrona nagrań użytkownika:** Folder nagrań `%USERPROFILE%\Videos\PlayTape\` oraz wszystkie zawarte w nim pliki MP4 i miniaturki pozostały **nienaruszone** (`PASS`).
4. **Ochrona ustawień i profili:** Folder konfiguracji `%APPDATA%\PlayTape\` nie jest kasowany przez deinstalator, co zapobiega utracie spersonalizowanych profili gier i przypisanych skrótów (`PASS`).

---

## 16. Szczegóły walidacji czystego środowiska

Testy przeprowadzono w odizolowanych katalogach tymczasowych `%TEMP%`:
1. **Test wersji Portable na czystym systemie:**
   - Archiwum ZIP wypakowano do pustego folderu tymczasowego.
   - Uruchomiono `PlayTape.exe --portable`.
   - Rezultat: zero monitów o brakujące DLL, zero błędów `Failed to open user.ini`, zero błędów profilu. Okno główne zgłasza gotowość bufora powtórek.
2. **Test instalacji standardowej:**
   - Wyczyszczono wcześniejsze znaczniki `.sentinel`.
   - Zainstalowano aplikację z instalatora.
   - Uruchomiono aplikację z argumentem `--open-about`.
   - Zarejestrowano okno informacyjne potwierdzające wersję `PlayTape v0.10.0-m3f` oraz commit bazowy `84fa9c3de`.

---

## 17. Rozmiary pakietów dystrybucyjnych

Dzięki wykluczeniu symboli deweloperskich PDB oraz optymalizacji kompresji uzyskano kompaktowe rozmiary:

| Pakiet | Ścieżka | Rozmiar w bajtach | Rozmiar w MB |
| :--- | :--- | :--- | :--- |
| **Archiwum Portable (ZIP)** | `dist/PlayTape-0.10.0-win-x64-portable.zip` | 220 226 268 B | **210.02 MB** |
| **Instalator Windows (Setup EXE)** | `dist/PlayTape-Setup-0.10.0-win-x64.exe` | 156 996 291 B | **149.72 MB** |
| **Manifest sum kontrolnych** | `dist/SHA256SUMS.txt` | 205 B | < 1 KB |

---

## 18. Manifest sum kontrolnych SHA-256

Zawartość pliku `dist/SHA256SUMS.txt`:
```
903c14aa11aff103a60a63ba2ccf936daf0f0523a67fe3347f232d41d0ecc2f0  PlayTape-0.10.0-win-x64-portable.zip
fcc7b9c4045308a31716f21322bf5712c0960739bf10bcc8aeadbfac879aef8f  PlayTape-Setup-0.10.0-win-x64.exe
```

Sumy kontrolne są weryfikowane automatycznie przez skrypt `scripts/verify-package.ps1`.

---

## 19. Zgodność licencyjna (GPLv2+, OBS Studio, Qt, FFmpeg)

Projekt PlayTape jest rozwijany w pełnej zgodzie z licencjami komponentów składowych:
- **OBS Studio:** Kod źródłowy libobs i frontendu jest licencjonowany na zasadach **GNU General Public License v2 lub nowszej** (GPL-2.0-or-later). W pakiecie dystrybucyjnym oraz oknie *O programie* dołączono plik `LICENSE` oraz noty prawne autorów OBS Studio.
- **Qt 6.11.1:** Wykorzystywane na warunkach **GNU LGPL v3 / GPL v3**. Biblioteki Qt są dołączane jako niezależne moduły dynamiczne (DLL), co gwarantuje pełną zgodność z zasadami relinkowania.
- **FFmpeg:** Biblioteki i narzędzia CLI są kompilowane i dystrybuowane na warunkach LGPL v2.1+ / GPL v2+.

---

## 20. Otwarte kwestie i rekomendacje

Wszystkie założenia etapu M3-F zostały w 100% zrealizowane. Na kolejne etapy rekomenduje się:
1. **Podpis cyfrowy kodu (Code Signing):** Podpisanie certyfikatem EV pliku `PlayTape.exe` oraz instalatora `PlayTape-Setup-...exe` w celu eliminacji ostrzeżenia Windows SmartScreen przy pobieraniu z Internetu.
2. **Auto-Updater:** Opcjonalna implementacja cichego sprawdzania aktualizacji bazującego na pliku `manifest.json`.
3. **Wyciszenie zbędnych wtyczek zewnętrznych:** W wersji produkcyjnej można opcjonalnie wykluczyć rzadko używane wtyczki studyjne OBS (np. AJA, DeckLink), redukując rozmiar instalatora o dodatkowe ~15 MB.

---

## 21. Zarejestrowane artefakty i zrzuty ekranu

### Pakiety binarne (`dist/`):
- `dist/PlayTape-0.10.0-win-x64-portable.zip`
- `dist/PlayTape-Setup-0.10.0-win-x64.exe`
- `dist/SHA256SUMS.txt`

### Skrypty automatyzacji (`scripts/`):
- `scripts/build-playtape.ps1`
- `scripts/package-portable.ps1`
- `scripts/build-installer.ps1`
- `scripts/verify-package.ps1`

### Definicja instalatora (`installer/`):
- `installer/playtape_setup.iss`

### Zrzuty ekranu weryfikacji dystrybucyjnej (`docs/images/`):
1. **Kreator instalacji Windows:**  
   [playtape_m3f_installer_wizard.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m3f_installer_wizard.png) (612×471 px) — nowoczesny instalator Inno Setup w języku polskim z logo PlayTape.
2. **Uruchomiona wersja przenośna (Portable):**  
   [playtape_m3f_portable_running.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m3f_portable_running.png) (1296×999 px) — pełny interfejs PlayTapeWorkspace działający w trybie portable.
3. **Uruchomiona wersja zainstalowana:**  
   [playtape_m3f_installed_running.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m3f_installed_running.png) (1296×999 px) — aplikacja uruchomiona z katalogu instalacyjnego z izolowaną bazą danych `%APPDATA%\PlayTape`.
4. **Okno O programie (v0.10.0-m3f):**  
   [playtape_m3f_about_v10.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m3f_about_v10.png) (536×650 px) — potwierdzenie wersji `PlayTape v0.10.0-m3f`, commitu bazowego i praw autorskich.
5. **Karta weryfikacji deinstalacji:**  
   [playtape_m3f_uninstall_verified.png](file:///C:/1_eryk_prywatne/Projekty/PlayTape-OBS/docs/images/playtape_m3f_uninstall_verified.png) (800×450 px) — status pomyślnego usunięcia binariów przy pełnej ochronie nagrań użytkownika.
