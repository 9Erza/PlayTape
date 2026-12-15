# PlayTape third-party notices

PlayTape is built on OBS Studio/libobs and uses third-party libraries. The full license texts are
in the `licenses/` directory of this package. This file is a summary, not a replacement for them.

| Component | License | Notes |
|---|---|---|
| PlayTape, OBS Studio, libobs, frontend and bundled OBS plugins | GPL-2.0-or-later | The release source archive identifies the exact PlayTape commit and bundled OBS plugin revisions. See the release materials for availability. |
| Qt 6 (Core, Gui, Widgets, Multimedia, MultimediaWidgets, Network, Svg, Xml) | LGPL-3.0 / GPL-3.0 | Dynamically linked DLLs; users may replace them. License texts are in `licenses/qt6/`. The dependency build is pinned in `CMakePresets.json`. |
| FFmpeg libraries and `ffmpeg.exe` / `ffprobe.exe` | GPL-3.0-or-later for the bundled build | FFmpeg n8.1.2 reports a GPLv3-or-later license. See `licenses/obs-deps/FFmpeg/COPYING.GPLv3` and the OBS dependency version in the release source manifest. |
| x264 (`libx264-164.dll`) | GPL-2.0-or-later | See `licenses/obs-deps/`. |
| Chromium Embedded Framework | BSD-3-Clause and component licenses | See `licenses/cef/LICENSE.txt` and `licenses/cef/CREDITS.html`. |
| curl | curl license | See `licenses/obs-deps/`. |
| zlib, Lua, libdatachannel, librist, SRT, mbedTLS and other bundled dependencies | permissive/GPL-compatible licenses | See the matching directories under `licenses/obs-deps/`. |
| OBS win-capture hooks | GPL-2.0-or-later | Official OBS 33.0.1 binaries; signatures preserved. |
| Red Hat Display, Text and Mono fonts (embedded in `playtape-core.dll`, not installed into Windows) | SIL OFL 1.1 | Copyright 2021 The Red Hat Project Authors; licence text in `plugins/playtape-core/frontend/theme/fonts/OFL.txt`. |
| Lucide icon shapes (in `plugins/playtape-core/frontend/icon_helper.cpp`) | ISC; parts derived from Feather are MIT | Copyright (c) Lucide Contributors; Feather portions Copyright (c) 2013-2023 Cole Bemis. |

Source code of the prebuilt dependencies is not part of the PlayTape source archive; versions and upstream
locations are listed in `docs/playtape/release/DEPENDENCY_SOURCES.md` inside that archive.

If a component is missing from this summary, the license text in `licenses/` takes precedence.
Report a packaging/licensing problem at https://github.com/9Erza/PlayTape/issues.
