# PlayTape third-party notices

PlayTape is built on OBS Studio/libobs and uses third-party libraries. The full license texts are
in the `licenses/` directory of this package. This file is a summary, not a replacement for them.

| Component | License | Notes |
|---|---|---|
| PlayTape, OBS Studio, libobs, frontend and bundled OBS plugins | GPL-2.0-or-later | The release source archive identifies the exact PlayTape commit and bundled OBS plugin revisions. The binary package as a whole is distributed under GPL-3.0 terms because FFmpeg is built with `--enable-gpl --enable-version3`. |
| Qt 6 (Core, Gui, Widgets, Multimedia, MultimediaWidgets, Network, Svg, Xml) | LGPL-3.0 / GPL-3.0 | Dynamically linked DLLs; users may replace them. License texts are in `licenses/qt6/`. The dependency build is pinned in `CMakePresets.json`. |
| FFmpeg libraries and `ffmpeg.exe` / `ffprobe.exe` | GPL-3.0-or-later for the bundled build | FFmpeg n8.1.2 reports a GPLv3-or-later license. See `licenses/obs-deps/FFmpeg/COPYING.GPLv3` and the OBS dependency version in the release source manifest. |
| x264 (`libx264-164.dll`) | GPL-2.0-or-later | See `licenses/obs-deps/`. |
| Chromium Embedded Framework 150.0.20 (Chromium 150.0.7871.252) | BSD-3-Clause and the licences of Chromium components (some LGPL) | See `licenses/cef/LICENSE.txt` and `licenses/cef/CREDITS.html`. Sources: https://github.com/chromiumembeddedframework/cef and https://chromium.googlesource.com/chromium/src/+/refs/tags/150.0.7871.252 |
| curl | curl license | See `licenses/obs-deps/`. |
| zlib, Lua, libdatachannel, librist, SRT, mbedTLS and other bundled dependencies | permissive/GPL-compatible licenses | See the matching directories under `licenses/obs-deps/`. |
| OBS win-capture hooks | GPL-2.0-or-later | Official OBS 33.0.1 binaries; signatures preserved. |
| Red Hat Display, Text and Mono fonts (embedded in `playtape-core.dll`, not installed into Windows) | SIL OFL 1.1 | Copyright 2021 The Red Hat Project Authors; text in `licenses/playtape/OFL-RedHat-fonts.txt`. |
| Lucide icon shapes (embedded in `playtape-core.dll`) | ISC; parts derived from Feather are MIT | Text in `licenses/playtape/LUCIDE-LICENSE.txt`. |
| Third-party code bundled inside the Qt libraries (HarfBuzz, FreeType, libpng, PCRE2, zlib, libwebp, libtiff, ...) | various permissive licences | Notices in `licenses/qt6/QT-THIRD-PARTY-NOTICES.txt`. |

Source code of the prebuilt dependencies is not part of the PlayTape source archive; versions and upstream
locations are listed in `docs/playtape/release/DEPENDENCY_SOURCES.md` inside that archive.

If a component is missing from this summary, the license text in `licenses/` takes precedence.
Report a packaging/licensing problem at https://github.com/9Erza/PlayTape/issues.
