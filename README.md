# PlayTape

Lightweight Windows 11 game recorder: automatic replay buffer when a game starts,
one-hotkey clip saving, a built-in clip library with trim/export, per-game
profiles, hardware encoding (NVENC / AMF / QSV). No accounts, no cloud,
no telemetry.

PlayTape is a **fork of [OBS Studio](https://github.com/obsproject/obs-studio)**
(base 33.0.1). It is not an official OBS project and is not affiliated with
the OBS Project.

- **Status:** v0.18.2 (private development) — see [docs/playtape/STATUS.md](docs/playtape/STATUS.md)
- **Roadmap:** [docs/playtape/ROADMAP.md](docs/playtape/ROADMAP.md)
- **Privacy (PL):** [docs/playtape/PRIVACY.md](docs/playtape/PRIVACY.md) — no accounts, cloud or telemetry
- **Architecture (PL):** [docs/playtape/ARCHITECTURE.md](docs/playtape/ARCHITECTURE.md)
- **Product vision (PL):** [docs/playtape/PRODUCT_VISION.md](docs/playtape/PRODUCT_VISION.md)
- **Build & run (PL):** [docs/playtape/DEVELOPMENT.md](docs/playtape/DEVELOPMENT.md)
- **For AI agents / contributors:** [AGENTS.md](AGENTS.md)
- Original OBS Studio readme: [README.rst](README.rst)

## Quick build (Windows)

```powershell
git clone --recursive https://github.com/9Erza/PlayTape.git
cd PlayTape
cmake --preset windows-x64
cmake --build --preset windows-x64 --parallel 8
.\build_x64\rundir\RelWithDebInfo\bin\64bit\PlayTape.exe --portable --multi
```

## License

GPL-2.0-or-later, same as OBS Studio (see [COPYING](COPYING) and
[docs/playtape/LICENSING.md](docs/playtape/LICENSING.md)).

Support: https://buymeacoffee.com/9erza
