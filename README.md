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
  <img src="docs/playtape/brand/capture-mirage.webp" width="960" alt="PlayTape Capture view showing the replay buffer and a recent Counter-Strike 2 clip from Mirage">
</p>

PlayTape is a standalone Windows app for game recording and instant replays. Save the last few seconds with a shortcut or record a full session, then find, trim, and export the moment you want to share. Your recordings stay on your PC. The interface is available in English and Polish, with no account required.

## First alpha

**PlayTape `0.20.0-alpha.1`** is in final testing for Windows 11 x64. The release is planned as a single Windows installer for the current user, with a Start menu shortcut. A public download is still pending.

1. Open **Start → PlayTape**. Pick where clips are saved, what audio to include, and how long the replay buffer should be.
2. Choose a recording preset and hardware codec. **Light** runs at up to **720p / 30 FPS**, **Standard** at up to **1080p / 60 FPS**, and **High** uses the monitor’s native resolution at **60 FPS**.
3. Start the replay buffer and use the shortcut shown in **Capture**. Open the saved clip in **Clips** to trim and export it.

Recording and replays require a compatible GPU and driver. PlayTape uses **NVIDIA NVENC**, **AMD AMF**, or **Intel Quick Sync**. The wizard recommends **AV1**, then **HEVC**, then **H.264** based on detected support. Hardware H.264 offers the widest playback compatibility.

**Po polsku:** pierwsza alfa jest w odbiorze. Po instalacji uruchom **Start → PlayTape**, wybierz folder i enkoder, a po zapisaniu pierwszej powtórki otwórz ją w zakładce **Klipy**. [Plan wydania (PL)](docs/playtape/INITIAL_RELEASE_PLAN.md) · [Notatki wydania (PL)](docs/playtape/release/0.20.0-alpha.1_NOTES_PL.md)

## From replay to finished clip

| Workflow | What you can do |
| --- | --- |
| **Capture** | Set the replay length, start the buffer manually or automatically for supported games, and configure game and microphone audio. |
| **Organize** | Browse your clips by date, filter by game, favorites, or Smart Clips, and preview recordings from their thumbnails. |
| **Edit and share** | Trim on the timeline, scrub with J/K/L, and export with 10 MB or 50 MB size presets for sharing. |
| **Set up Studio** | Create scenes with game, window, or display capture, plus camera, image, text, and browser sources. |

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

This section is for contributors with repository access. [Project status (PL)](docs/playtape/STATUS.md)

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
