<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/playtape/brand/wordmark-dark.webp">
    <img src="docs/playtape/brand/wordmark-light.webp" width="370" alt="PlayTape">
  </picture>
</p>

<p align="center"><strong>Record, replay, and edit game clips on Windows 11.</strong></p>

<p align="center">
  <a href="https://erza.studio/playtape/">Explore PlayTape</a> ·
  <a href="#first-alpha">First alpha</a> ·
  <a href="#build-on-windows">Build from source</a> ·
  <a href="docs/playtape/ROADMAP.md">Roadmap</a> ·
  <a href="https://buymeacoffee.com/9erza">Support the project</a>
</p>

<p align="center">
  <img src="docs/playtape/screenshots/start.png" width="960" alt="PlayTape Start view with the active replay buffer and recent clips">
</p>

PlayTape is a free, open-source Windows app for game recording and instant replays. It is an independent fork of [OBS Studio](https://github.com/obsproject/obs-studio) (not affiliated with or endorsed by the OBS Project), a hobby project with no paid features. Save the last few seconds with a shortcut or record a full session, then find, trim, and export the moment you want to share. Your recordings stay on your PC. The interface is available in English and Polish, with no account required.

## First alpha

**PlayTape `0.20.0-alpha.1`** is the first public alpha for Windows 11 x64: a single installer for the current user, or a portable ZIP. Download it from [Releases](https://github.com/9Erza/PlayTape/releases) together with SHA-256 sums and the corresponding source code. **The installer and the app are not code-signed**, so Windows SmartScreen may warn you. It is alpha software: expect bugs, and read the limitations in the release notes first.

1. Open **Start → PlayTape**. Pick where clips are saved, what audio to include, and how long the replay buffer should be.
2. Choose a recording preset and hardware codec. **Light** runs at up to **720p / 30 FPS**, **Standard** at up to **1080p / 60 FPS**, and **High** uses the monitor’s native resolution at **60 FPS**.
3. Start the replay buffer and use the shortcut shown in **Capture**. Open the saved clip in **Clips** to trim and export it.

Recording and replays require a compatible GPU and driver. PlayTape uses **NVIDIA NVENC**, **AMD AMF**, or **Intel Quick Sync**. The wizard recommends **AV1**, then **HEVC**, then **H.264** based on detected support. Hardware H.264 offers the widest playback compatibility.

### Native Windows Capture

In versions after `0.20.0-alpha.1`, PlayTape records with Windows' own capture APIs: **Window Capture** (Windows Graphics Capture) and, only if you choose it, **Display Capture**. OBS Game Capture is removed: PlayTape ships no DLL injection, in-process hooks or drivers. Display Capture records everything on that monitor, so PlayTape never switches to it by itself. Some games cannot be captured: protected content stays black, exclusive fullscreen may not work (use borderless or windowed), and a minimised window has no picture. No anti-cheat vendor has approved or certified PlayTape.

**Po polsku:** pierwsza alfa jest dostępna w [Releases](https://github.com/9Erza/PlayTape/releases) (instalator i wersja przenośna, sumy SHA-256, źródła). **Instalator i aplikacja nie są podpisane cyfrowo**, więc SmartScreen może ostrzegać. Po instalacji uruchom **Start → PlayTape**, wybierz folder i enkoder, a po zapisaniu pierwszej powtórki otwórz ją w zakładce **Klipy**. To wersja alfa: zobacz ograniczenia w notatkach wydania. [Plan wydania (PL)](docs/playtape/release/RELEASE.md) · [Notatki wydania (PL)](docs/playtape/release/0.20.0-alpha.1_NOTES_PL.md)

## From replay to finished clip

| Workflow | What you can do |
| --- | --- |
| **Capture** | Set the replay length, start the buffer manually or automatically for supported games, and configure game and microphone audio. |
| **Organize** | Browse your clips by date, filter by game, favorites, or Smart Clips, and preview recordings from their thumbnails. |
| **Edit and share** | Trim on the timeline, scrub with J/K/L, and export with 10 MB or 50 MB size presets for sharing. |
| **Set up Studio** | Create scenes with window or display capture, plus camera, image, text, and browser sources. |

<table>
  <tr>
    <td width="50%"><img src="docs/playtape/screenshots/library.png" alt="PlayTape clip library grouped by day"></td>
    <td width="50%"><img src="docs/playtape/screenshots/editor.png" alt="PlayTape editor with the trim timeline and export presets"></td>
  </tr>
  <tr>
    <td><strong>Clip library</strong></td>
    <td><strong>Clip editor</strong></td>
  </tr>
</table>

The screenshots show the interface filled with sample data and colour-bar test footage, not real gameplay. [More screenshots in English and Polish](https://erza.studio/playtape/)

## Build on Windows

[Project status (PL)](docs/playtape/STATUS.md)

You’ll need Windows 11 x64, Visual Studio 2026 Build Tools with C++, Windows SDK 10.0.26100, CMake 3.28 or later, Python, and Git.

```powershell
git clone --recurse-submodules https://github.com/9Erza/PlayTape.git
cd PlayTape
cmake --preset windows-x64
cmake --build --preset windows-x64 --parallel 8

Push-Location .\build_x64\rundir\RelWithDebInfo\bin\64bit
.\PlayTape.exe --portable --multi
Pop-Location
```

[Development guide (PL)](docs/playtape/DEVELOPMENT.md) · [Manual test checklist (PL)](docs/playtape/MANUAL_TEST_CHECKLIST.md) · [Privacy (PL)](docs/playtape/PRIVACY.md)

## Project and license

PlayTape is developed by 9Erza at Erza Studio. [Erza Studio](https://erza.studio/) · [9Erza on GitHub](https://github.com/9Erza) · [Buy Me a Coffee](https://buymeacoffee.com/9erza)

PlayTape is an independent, free fork of OBS Studio 33.0.1 by the OBS Project and its contributors. It is not affiliated with, endorsed by, or supported by the OBS Project; "OBS" and "OBS Studio" belong to their owners. The OBS code keeps its original copyright and attribution ([AUTHORS](AUTHORS)), and PlayTape's own code is released under the same GPL-2.0-or-later license. Release packages also contain FFmpeg built under GPL-3.0, Qt under LGPL-3.0, and other third-party components, so a binary package as a whole is distributed under GPL-3.0 terms; sources and notices are listed in the [licensing notes (PL)](docs/playtape/LICENSING.md) and in every release. PlayTape has no monetization plans; the support link is a voluntary donation that unlocks nothing.

[License](COPYING) · [OBS Studio](https://github.com/obsproject/obs-studio) · [Upstream README](README.rst)
