#!/usr/bin/env python3
"""Generate the small PlayTape notification WAV files (UX-01).

The files are committed to the repository; this script documents how they were made
and lets us regenerate them without external assets. Output: 16-bit mono, 44.1 kHz.
"""

from __future__ import annotations

import math
import struct
import wave
from pathlib import Path

SAMPLE_RATE = 44100


def tone(freq: float, seconds: float, volume: float = 0.35) -> list[float]:
    count = int(SAMPLE_RATE * seconds)
    fade = max(1, int(SAMPLE_RATE * 0.015))
    samples: list[float] = []
    for i in range(count):
        envelope = min(1.0, i / fade, (count - 1 - i) / fade)
        samples.append(volume * envelope * math.sin(2.0 * math.pi * freq * i / SAMPLE_RATE))
    return samples


def silence(seconds: float) -> list[float]:
    return [0.0] * int(SAMPLE_RATE * seconds)


def write_wav(path: Path, samples: list[float]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(SAMPLE_RATE)
        frames = b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s)) * 32767)) for s in samples)
        wav.writeframes(frames)


def main() -> None:
    out = Path(__file__).resolve().parents[1] / "plugins" / "playtape-core" / "data" / "sounds"
    write_wav(out / "saved.wav", tone(880.0, 0.12) + silence(0.03) + tone(1174.66, 0.16))
    write_wav(out / "error.wav", tone(220.0, 0.18, 0.4) + silence(0.03) + tone(164.81, 0.24, 0.4))
    print(f"Wrote {out / 'saved.wav'} and {out / 'error.wav'}")


if __name__ == "__main__":
    main()
