<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/playtape/brand/wordmark-dark.webp">
    <img src="docs/playtape/brand/wordmark-light.webp" width="370" alt="PlayTape">
  </picture>
</p>

<p align="center"><strong>Record, replay, and edit game clips on Windows 11.</strong></p>

<p align="center">
  <a href="https://erza.studio/playtape/">Explore PlayTape</a> ·
  <a href="#build-on-windows">Build from source</a> ·
  <a href="docs/playtape/ROADMAP.md">Roadmap</a> ·
  <a href="https://buymeacoffee.com/9erza">Support the project</a>
</p>

<p align="center">
  <img src="docs/playtape/brand/capture-mirage.webp" width="960" alt="PlayTape Capture view showing the replay buffer and a recent Counter-Strike 2 clip from Mirage">
</p>

PlayTape is a standalone Windows app. Save the last few seconds with a global shortcut or record a full session, then find, trim, and export the moment you want to share. Your recordings stay on your PC. The interface is available in English and Polish.

## From replay to finished clip

| Workflow | What you can do |
| --- | --- |
| **Capture** | Set the replay length, start the buffer manually or automatically for supported games, and configure game and microphone audio. |
| **Organize** | Browse your clips by date, filter by game, favorites, or Smart Clips, and preview recordings from their thumbnails. |
| **Edit and share** | Trim on the timeline, scrub with J/K/L, and export with 10 MB or 50 MB size presets for sharing. |
| **Set up Studio** | Create scenes with game, window, or display capture, plus camera, image, text, and browser sources. Use NVENC, AMF, or QSV when supported. |

<table>
  <tr>
    <td width="50%"><img src="docs/playtape/brand/library-mirage.webp" alt="PlayTape clip library with the Mirage recording"></td>
    <td width="50%"><img src="docs/playtape/brand/editor-mirage.webp" alt="PlayTape editor showing Mirage gameplay, the trim timeline, and export settings"></td>
  </tr>
  <tr>
    <td><strong>Clip library</strong></td>
    <td><strong>Clip editor</strong></td>
  </tr>
</table>

The screenshots show real Counter-Strike 2 footage from Mirage opened in PlayTape. [More screenshots in English and Polish](https://erza.studio/playtape/)

## Build on Windows

PlayTape 0.19 is in development. The current build and verification status is documented in the repository. [Project status (PL)](docs/playtape/STATUS.md)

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

PlayTape is a fork of OBS Studio 33.0.1 and is distributed under GPL-2.0-or-later. [License](COPYING) · [OBS Studio](https://github.com/obsproject/obs-studio) · [Upstream README](README.rst)
