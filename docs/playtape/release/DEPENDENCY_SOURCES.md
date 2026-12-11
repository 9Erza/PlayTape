# Źródła gotowych zależności - czego brakuje (REL-01)

Stan 2026-12-11 dla `0.20.0-alpha.1`. Nasze archiwum źródeł zawiera PlayTape, OBS Studio 33.0.1 i submoduły
(`obs-browser`, `obs-websocket`, `libdshowcapture`). **Nie zawiera źródeł żadnej z bibliotek poniżej** i nie mamy
ich kopii obok instalatora. To jest otwarta bramka wydania. Dokument opisuje fakty techniczne, nie jest poradą prawną.

Skąd są binaria: pakiety `obs-deps` w wersji `2026-10-23` (przypięte w `CMakePresets.json`). Skrypty budowy, łatki
i sumy: <https://github.com/obsproject/obs-deps/tree/2026-10-23> - to repo też trzeba zarchiwizować obok źródeł.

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

Hooki `win-capture` to oficjalne binaria OBS 33.0.1 - ich źródła są w naszym archiwum. VLC nie jest dystrybuowane
(`vlc-video` używa zainstalowanego VLC).

## Co zamknie bramkę

1. Pobrać archiwa źródeł z sekcji 1 i 2 w przypiętych wersjach oraz repo `obs-deps` z tagiem `2026-10-23`.
2. Dołączyć je jako pliki tego samego GitHub Release co instalator, z SHA-256.
3. Rozstrzygnąć CEF (sekcja 3).
