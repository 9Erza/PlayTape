# Źródła gotowych zależności (REL-01, REL-18)

Stan 2026-12-16. Od `0.20.0-alpha.2` wydanie ma tylko instalator, a te źródła są **linkowane w opisie wydania**, nie załączane
(decyzja właściciela); poniższy opis pobierania i załączania przez `release.ps1` dotyczy wariantu z załącznikami. Archiwum źródeł PlayTape zawiera PlayTape, OBS Studio 33.0.1 i submoduły
(`obs-browser`, `obs-websocket`, `libdshowcapture`). Źródła bibliotek z sekcji 1 i MPL (SRT, libdatachannel) oraz repo
`obs-deps` w tagu `2026-10-23` (skrypty budowy, łatki, sumy pozostałych bibliotek) pobiera
`scripts/fetch-dependency-sources.ps1` do `dist/dependency-sources/` wraz z `SHA256SUMS-dependency-sources.txt`.
Oczekiwana lista (nazwy, wersje, adresy, sumy) jest w [`dependency-sources.json`](dependency-sources.json): każde
archiwum sprawdzane jest po *sumie zawartości* (SHA-256 z listy plików w środku), bo GitHub generuje archiwa
na żądanie i może zmienić ich bajty bez zmiany źródeł; sumę samego archiwum przypięto tylko tam, gdzie źródło jest
stabilne (Qt, LAME). Pobranie idzie do pliku `.part`, jest weryfikowane (kompletność, suma) i dopiero wtedy
przenoszone. `scripts/release.ps1` dołącza te pliki do tego samego wydania co instalator, ale tylko gdy folder
zawiera dokładnie to, co w manifeście (publikacja bez tego jest blokowana). Dokument opisuje fakty
techniczne, nie jest poradą prawną.

Skąd są binaria: pakiety `obs-deps` w wersji `2026-10-23` (przypięte w `CMakePresets.json`). Skrypty budowy, łatki
i sumy: <https://github.com/obsproject/obs-deps/tree/2026-10-23>.

## 1. Wymagane przez GPL / LGPL (brakuje wszystkich)

| Biblioteka | Wersja | Jak trafia do paczki | Źródło |
|---|---|---|---|
| FFmpeg (build GPLv3: `av*.dll`, `sw*.dll`, `ffmpeg.exe`, `ffprobe.exe`) | 8.1.2, commit `38b8833` | DLL i EXE | <https://github.com/FFmpeg/FFmpeg> |
| x264 | r3106, commit `eaa68fa` | `libx264-164.dll` | <https://github.com/mirror/x264> |
| LAME (LGPL) | 3.100 | wewnątrz FFmpeg | <https://sourceforge.net/projects/lame/files/lame/3.100/> |
| Qt (`qtbase`, `qtmultimedia`, `qtsvg`, `qtimageformats`; LGPLv3) | 6.11.1 | DLL i wtyczki | <https://download.qt.io/archive/qt/6.11/6.11.1> |

## 2. Pozostałe biblioteki w tych samych binariach (licencje permisywne lub słaby copyleft)

GPL wymaga źródeł „odpowiadających” całemu programowi, więc te też warto dołączyć.

| Biblioteka | Wersja | Jak trafia do paczki |
|---|---|---|
| aom / SVT-AV1 / libvpx | 3.13.1 / 2.3.0 / 1.14.1 | wewnątrz FFmpeg |
| opus / libogg / libvorbis / libtheora | 1.5.2 / 1.3.5 / 1.3.7 / 1.1.1 | wewnątrz FFmpeg |
| Mbed TLS (Apache-2.0 / GPL-2.0+) | 3.6.4 | wewnątrz librist, SRT, libdatachannel |
| SRT (MPL-2.0) / librist / libdatachannel (MPL-2.0) | 1.5.2 / 0.2.7 / 0.24.2 | `srt.dll`, `librist.dll`, `datachannel.dll` |
| curl / zlib / LuaJIT | 8.12.1 / 1.3.1 / 2.1 | `libcurl.dll`, `zlib.dll`, `lua51.dll` |
| FreeType, libpng, jansson, rnnoise, speexdsp, AJA ntv2 | wg skryptów `obs-deps` | wkompilowane w moduły OBS |
| Tylko nagłówki: nlohmann-json, qrcodegen, websocketpp, asio, uthash, simde, AMF, nv-codec-headers, VPL, VST3 SDK, WIL | wg skryptów `obs-deps` | wkompilowane w moduły OBS |

## 3. CEF / Chromium (moduł `obs-browser`)

CEF `150.0.20` (commit `628ec9a`) i Chromium `150.0.7871.252`, paczka z `cdn-fastly.obsproject.com`.
BSD i licencje komponentów (`licenses/cef/CREDITS.html`; część komponentów jest na LGPL). Pełne źródła Chromium to
dziesiątki GB i nie da się ich rozsądnie dołączyć jako pliku wydania.
**Do decyzji właściciela:** czy pierwsza alfa potrzebuje `obs-browser` (źródło „przeglądarka” w Studio).
Usunięcie go z paczki usuwa cały ten punkt.

## Nie dotyczy

VLC nie jest dystrybuowane
(`vlc-video` używa zainstalowanego VLC).

## Co jest dołączone do wydania, a co nie

| Dołączone jako pliki wydania (z SHA-256) | FFmpeg n8.1.2, x264 `eaa68fa`, LAME 3.100, Qt 6.11.1 (`qtbase`, `qtmultimedia`, `qtsvg`, `qtimageformats`), SRT 1.5.2, libdatachannel 0.24.2, `obs-deps` 2026-10-23 |
|---|---|
| Tylko wersje i adresy (licencje permisywne, bez obowiązku dołączania źródeł) | biblioteki z sekcji 2 poza SRT/libdatachannel; ich dokładne źródła i sumy wskazują skrypty `obs-deps` |
| CEF / Chromium | Zostaje w paczce (decyzja właściciela, DEC-3). Źródła: CEF `628ec9a` <https://github.com/chromiumembedded/cef> i Chromium `150.0.7871.252` <https://chromium.googlesource.com/chromium/src/+/refs/tags/150.0.7871.252>; teksty licencji w `licenses/cef/`. Notatki wydania zawierają pisemną ofertę dostarczenia źródeł na żądanie. |

Zamknięcie bramki REL-01 po stronie technicznej: `fetch-dependency-sources.ps1` + `release.ps1` + notatki wydania. Ocena
prawna (czy to wystarcza dla CEF/Chromium) należy do właściciela; nic nie zostało opublikowane przed jej wykonaniem.
