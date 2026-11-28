<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/playtape/brand/wordmark-dark.webp">
    <img src="docs/playtape/brand/wordmark-light.webp" width="370" alt="PlayTape">
  </picture>
</p>

<p align="center"><strong>Game recording, instant replays, and clip editing for Windows&nbsp;11.</strong></p>

<p align="center">
  <a href="https://erza.studio/">Erza Studio</a> ·
  <a href="docs/playtape/STATUS.md">Project status</a> ·
  <a href="docs/playtape/ROADMAP.md">Roadmap</a> ·
  <a href="https://buymeacoffee.com/9erza">Support PlayTape</a>
</p>

<p align="center">
  <img src="docs/playtape/brand/games-demo.webp" width="960" alt="PlayTape Games dashboard with the replay buffer, a recent Counter-Strike 2 clip, and recording settings">
</p>

PlayTape buffers your game in the background so you can save the last few seconds with a global shortcut. Open the replay in the clip library, trim it on the timeline, and export the part you want to share. Clips stay on your PC.

<p align="center">
  <img src="docs/playtape/brand/library-selection-demo.webp" width="960" alt="PlayTape clip library with multiple clips selected for favorites, copying, or moving to the Recycle Bin">
</p>

## What you can do

- **Save a replay or record a full session.** Set a buffer length, choose your shortcuts, and let game detection start the buffer when a supported game opens.
- **Find the clip you want.** Search by title or game, go through favorites and Smart Clips, and move across a thumbnail to preview a recording.
- **Trim and export.** Set in and out points, adjust with keyboard controls, and use the 10 MB or 50 MB presets when sharing size matters.
- **Build your scene.** Switch or create scenes in Studio, add game/window/display capture, a camera, text, an image, or a URL overlay.
- **Set up capture for your PC.** Choose per-game profiles, configure game and microphone audio, and use NVENC, AMF, or QSV when supported.

The interface is available in English and Polish. PlayTape works without a PlayTape account, cloud storage, or telemetry. [Privacy details (PL)](docs/playtape/PRIVACY.md)

## Build on Windows

PlayTape 0.19 is in private development. The status page records what has been built and what still needs testing in real games. [Current status (PL)](docs/playtape/STATUS.md)

Use Windows 11 x64, Visual Studio 2026 Build Tools with C++, Windows SDK 10.0.26100, CMake 3.28 or newer, Python, and Git.

```powershell
git clone --recurse-submodules https://github.com/9Erza/PlayTape.git
cd PlayTape
cmake --preset windows-x64
cmake --build --preset windows-x64 --parallel 8
Push-Location .\build_x64\rundir\RelWithDebInfo\bin\64bit
.\PlayTape.exe --portable --multi
Pop-Location
```

Run `.\scripts\agent-check.ps1 -Tour` from the repository root to build, test, validate both locales, and capture the UI. [Development guide (PL)](docs/playtape/DEVELOPMENT.md)

## Project and license

PlayTape is an independent fork of OBS Studio 33.0.1, licensed under GPL-2.0-or-later. [License](COPYING) · [OBS Studio](https://github.com/obsproject/obs-studio) · [Original OBS README](README.rst)

PlayTape is developed by 9Erza at Erza Studio. If you’d like to support its development, you can do so through Buy Me a Coffee. [Erza Studio](https://erza.studio/) · [9Erza on GitHub](https://github.com/9Erza) · [Buy Me a Coffee](https://buymeacoffee.com/9erza)
