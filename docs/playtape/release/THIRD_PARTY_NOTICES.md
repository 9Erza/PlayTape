# PlayTape third-party notices

PlayTape is built on OBS Studio/libobs and uses third-party libraries. The full license texts are
in the `licenses/` directory of this package. This file is a summary, not a replacement for them.

| Component | License | Notes |
|---|---|---|
| PlayTape, OBS Studio, libobs, frontend and bundled OBS plugins | GPL-2.0-or-later | Corresponding source for this build is published with the release; see the repository/source link. |
| Qt 6 (Core, Gui, Widgets, Multimedia, MultimediaWidgets, Network, Svg, Xml) | LGPL-3.0 / GPL-3.0 | Dynamically linked DLLs; users may replace them. Source and license texts: `licenses/qt6/`. |
| FFmpeg libraries and `ffmpeg.exe` / `ffprobe.exe` | LGPL-2.1-or-later; this build includes x264 and is distributed under GPL-2.0-or-later | Source and build configuration are available with the corresponding sources. |
| x264 (`libx264-164.dll`) | GPL-2.0-or-later | See `licenses/obs-deps/`. |
| Chromium Embedded Framework / `obs-browser` | BSD-3-Clause | See `licenses/cef/`. |
| curl | curl license | See `licenses/obs-deps/`. |
| zlib, Lua, libdatachannel, librist, SRT, mbedTLS and other bundled dependencies | permissive/GPL-compatible licenses | See the matching directories under `licenses/obs-deps/`. |
| OBS win-capture hooks | GPL-2.0-or-later | Official OBS 33.0.1 binaries; signatures preserved. |

If a component is missing from this summary, the license text in `licenses/` takes precedence.
Report a packaging/licensing problem at https://github.com/9Erza/PlayTape/issues.
