# PlayTape — Polityka Licencyjna i Zgodność Prawna (Licensing & Legal Compliance)

## 1. Status Licencyjny OBS Studio (Upstream)

Oryginalny kod źródłowy OBS Studio jest objęty licencją:
**GNU General Public License version 2 (GPL-2.0) lub dowolnej późniejszej (GPL-2.0-or-later)**.

### Zasady nienaruszalności w projekcie PlayTape:
1. **Zachowanie atrybucji**:
   - Wszystkie oryginalne nagłówki praw autorskich, plik licencji `COPYING`, lista autorów `AUTHORS` oraz powiązane pliki licencyjne submodułów i bibliotek zależnych pozostają nienaruszone.
   - W oknie „O programie” (About) oraz w dokumentacji PlayTape znajduje się wyraźna informacja o wykorzystaniu silnika OBS Studio oraz atrybucja dla autorów i kontrybutorów projektu OBS Project.
2. **Zakaz usuwania licencji bazowej**:
   - Nie wolno usuwać ani nadpisywać licencji OBS Studio własnymi notami copyright.

---

## 2. Licencjonowanie Zmian i Własnego Kodu PlayTape

Wszelki nowy kod tworzony bezpośrednio w ramach projektu PlayTape (w tym moduły detekcji gier, menedżer biblioteki klipów, kontroler bufora powtórek oraz komponenty interfejsu Qt 6) podlega następującym wytycznym:

- **Licencja projektu**: **GPL-2.0-or-later** (zgodnie z `COPYING` i licencją OBS Studio).
- Qt 6 jest linkowane dynamicznie (LGPLv3/GPLv3), dlatego użytkownik może podmienić biblioteki DLL. Dołączony FFmpeg jest zbudowany z `--enable-gpl --enable-version3`, więc paczka binarna jako całość jest dystrybuowana na warunkach GPL-3.0 (kod PlayTape pozostaje GPL-2.0-or-later); szczegóły w sekcji 3.
- Cały kod PlayTape jest udostępniany na zasadach wolnego oprogramowania w publicznym repozytorium https://github.com/9Erza/PlayTape. Źródła gotowych zależności dołącza wydanie (`release/DEPENDENCY_SOURCES.md`).
- Dokładne teksty licencji wszystkich DLL z paczki są w katalogu `licenses/`, a podsumowanie
  w `THIRD_PARTY_NOTICES.md`; `scripts/verify-package.ps1` sprawdza ich obecność w stagingu
  i instalacji.

---

## 3. Audyt techniczny dystrybuowanych zależności (2026-12-15)

To audyt techniczny, nie porada prawna. Metoda: spis wszystkich 92 plików DLL/EXE w paczce przenośnej `0.20.0-alpha.1`,
odczyt konfiguracji `ffmpeg.exe -version`, porównanie z oficjalnym archiwum OBS Studio 33.0.1 (porównanie nazw i sum
SHA-256), przegląd katalogu `licenses/` i archiwów źródeł z `release/dependency-sources.json`.

| Składnik | Stan zweryfikowany | Wymaganie i jak jest spełnione |
|---|---|---|
| PlayTape, libobs, frontend, wtyczki OBS | GPL-2.0-or-later (SPDX w plikach). Wyjątki w wysyłanych wtyczkach: część `obs-qsv11` jest na BSD-3-Clause **lub** GPL-2.0-only (używana jako BSD-3), `FlowLayout` na BSD-3-Clause. | Źródła: `PlayTape-<wersja>-sources.zip` z commitem i submodułami; zachowane `COPYING`, `AUTHORS`, nagłówki. |
| FFmpeg 8.1.2 (`avcodec`…, `ffmpeg.exe`, `ffprobe.exe`) | Konfiguracja z `ffmpeg -version`: `--enable-gpl --enable-version3` z libaom, SVT-AV1, libtheora, LAME, libx264, libopus, libvorbis, libvpx, librist, libsrt. To GPL-3.0-or-later. Według `dumpbin /dependents`: `avcodec` ładuje osobną `libx264-164.dll`, `avformat` osobne `librist.dll` i `srt.dll`; aom, SVT-AV1, theora, LAME, opus, vorbis i vpx są wkompilowane w `avcodec`. | Skutek: paczka binarna jako całość jest dystrybuowana na warunkach GPL-3.0 (kod GPL-2.0-or-later wolno łączyć z GPL-3.0). Źródła: FFmpeg n8.1.2 i x264 `eaa68fa` jako pliki wydania; skrypty budowy i łatki: repo `obs-deps` w tagu `2026-10-23` (to samo CI OBS zbudowało te DLL). Teksty: `licenses/obs-deps/`. |
| Qt 6.11.1 (Core, Gui, Widgets, Network, Svg, Xml, **Multimedia**, **MultimediaWidgets**, wtyczki obrazów i TLS) | LGPL-3.0 / GPL-3.0, ładowane dynamicznie. Multimedia, MultimediaWidgets i `qschannelbackend` są dodatkiem względem oficjalnego OBS. | Źródła czterech modułów w wydaniu; skrypty/łatki Qt w `obs-deps`. Użytkownik może podmienić DLL. Noty bibliotek wkompilowanych w Qt (HarfBuzz, FreeType, libpng, PCRE2 i in.): `licenses/qt6/QT-THIRD-PARTY-NOTICES.txt` (generuje je `scripts/gen_qt_notices.py` z archiwów źródeł). |
| SRT 1.5.2, libdatachannel 0.24.2 | MPL-2.0 (osobne `srt.dll` i `datachannel.dll`), bez zmian po naszej stronie. | Źródła obu bibliotek jako pliki wydania; informacja o miejscu źródeł w notatkach wydania. |
| LAME 3.100 | LGPL-2.0-or-later, wkompilowany w `avcodec` (GPL). | Źródła w wydaniu, tekst w `licenses/obs-deps/lame/`. |
| CEF 150.0.20 / Chromium 150.0.7871.252 (`obs-browser`) | BSD-3-Clause oraz licencje komponentów Chromium (część na LGPL i inne), pakiet CEF z CDN OBS, ten sam rodzaj buildu, który OBS dołącza do oficjalnych wydań. | `licenses/cef/LICENSE.txt` i `CREDITS.html` w paczce. Źródła CEF i Chromium są publiczne (adresy w `release/DEPENDENCY_SOURCES.md`); nie dołączamy ich do wydania (ok. 1 GB), notatki wydania podają miejsce i adres na prośbę. Źródło przeglądarkowe w Studio zostaje. |
| Hooki przechwytywania (`graphics-hook*`, `inject-helper*`, `get-graphics-offsets*`) | Sześć plików identycznych bajt w bajt z oficjalnym OBS 33.0.1 (podpisane). | Te same źródła OBS 33.0.1; podpisy zachowane. |
| Czcionki Red Hat (OFL 1.1), kształty ikon Lucide (ISC/MIT) | Wkompilowane w `playtape-core.dll`. | Teksty licencji: `licenses/playtape/` (od następnej paczki; 0.20.0-alpha.1 miała je tylko w repozytorium, uzupełnione jako osobny plik wydania). |
| curl, zlib, Lua, mbedTLS, libpng, freetype i pozostałe z `obs-deps` | Permisywne lub zgodne z GPL (MIT, BSD, zlib, Apache-2.0 lub GPL-2.0+). | Teksty w `licenses/obs-deps/` (`verify-package.ps1` sprawdza obecność). |

Różnice względem oficjalnego OBS 33.0.1 (porównanie plików): dodane `ffmpeg.exe`, `ffprobe.exe`, `playtape-core.dll`,
`PlayTape.exe`, `Qt6Multimedia`, `Qt6MultimediaWidgets`, `qschannelbackend.dll`; brak `obs64.exe`. Poza hookami żaden
plik nie jest identyczny z oficjalnym (PlayTape buduje kod z własnych źródeł i bierze `obs-deps`/CEF w przypiętych
wersjach), więc nie twierdzimy, że binaria są takie same jak oficjalne.

### Co zostaje otwarte

- Źródła CEF/Chromium nie są plikami wydania. Jeśli właściciel albo prawnik uzna, że LGPL-owe części Chromium wymagają
  dołączenia źródeł do każdej paczki, trzeba je pobrać (adresy w `DEPENDENCY_SOURCES.md`) i dodać jako pliki wydania.
- Ocena prawna całości (zgodność GPL-3.0 z pozostałymi składnikami, patenty kodeków H.264/AAC, znaki towarowe) nie była
  wykonana przez prawnika; nie deklarujemy pełnej zgodności prawnej.
- 0.20.0-alpha.1: brakujące teksty OFL/Lucide/Qt-third-party są osobnym plikiem wydania, bez zmiany instalatora.

---

## 4. Ochrona Znaków Towarowych i Tożsamość Marki (Trademark Guidelines)

1. **Brak asocjacji**:
   - Nazwa „PlayTape” stanowi niezależną tożsamość.
   - Projekt w żaden sposób nie sugeruje, że jest oficjalnym produktem, następcą ani partnerem „OBS Project” lub „Open Broadcaster Software”.
2. **Zakaz używania logotypu OBS**:
   - Logotyp i oficjalna symbolika graficzna OBS Studio nie są wykorzystywane jako ikona aplikacji, logo instalatora ani element identyfikacji wizualnej PlayTape.
   - Wszelkie materiały graficzne, ikony i stylistyka interfejsu są tworzone jako unikalne zasoby projektu PlayTape.
3. **Klauzula informacyjna (Disclaimer)**:
   ```
   PlayTape is an independent project and is not affiliated with, endorsed by, 
   or officially connected to the OBS Project or Open Broadcaster Software. 
   OBS and OBS Studio are registered trademarks of their respective owners.
   ```

---

## 5. Brak monetyzacji

PlayTape jest darmowym, hobbystycznym projektem open source. Właściciel nie planuje monetyzacji, sprzedaży ani płatnych
funkcji (decyzja z 2026-12-15, zastępuje DEC-7). Dobrowolne wsparcie (Buy Me a Coffee) niczego nie odblokowuje.
