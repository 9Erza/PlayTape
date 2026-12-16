#!/usr/bin/env python3
"""Compare PlayTape capture with official OBS on a synthetic workload. Opens real windows.

    python -I scripts/bench/measure_capture.py --work scratch/bench --runs 3

<work> must hold capture_workload.exe (from capture_workload.cpp), obs/ (the official OBS 33.0.1
portable ZIP, extracted) and playtape/ (a fresh PlayTape portable package). Their config folders are
overwritten. obs_game injects the official OBS hook, only into the synthetic workload: never run it
next to a protected game. Esc in the workload window stops the whole series.
"""

from __future__ import annotations

import argparse
import ctypes
import ctypes.wintypes as wintypes
import json
import re
import shutil
import statistics
import subprocess
import sys
import time
from pathlib import Path

WORKLOAD_WINDOW = "PlayTapeBench:PlayTapeBench:capture_workload.exe"
RECORD_FPS = 60
ENCODER = {"rate_control": "CBR", "bitrate": 40000, "preset": "quality", "keyint_sec": 2, "profile": "high", "bf": 2}
# scenario -> (recorder folder or None, capture source id)
SCENARIOS = {
    "none": (None, None),
    "obs_game": ("obs", "game_capture"),
    "obs_window": ("obs", "window_capture"),
    "playtape_window": ("playtape", "window_capture"),
    "playtape_display": ("playtape", "monitor_capture"),
}
LOG_COUNTS = {
    "render_lag": r"lagged frames due to rendering lag/stalls: (\d+)",
    "encode_lag": r"skipped frames due to encoding lag: (\d+)",
    "output_frames": r"Total frames output: (\d+)",
}
SAMPLER = """
while ($true) {{
  $engines = Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine |
    Where-Object {{ $_.Name -like 'pid_{pid}_*' }}
  $memory = Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUProcessMemory |
    Where-Object {{ $_.Name -like 'pid_{pid}_*' }}
  $byType = @{{}}
  foreach ($e in $engines) {{ $type = $e.Name -replace '^.*engtype_', ''; $byType[$type] += $e.UtilizationPercentage }}
  @{{ gpu = $byType; vram = ($memory | Measure-Object DedicatedUsage -Sum).Sum }} | ConvertTo-Json -Compress
  Start-Sleep -Seconds 3
}}
"""


def source_settings(source: str, monitor_id: str) -> dict:
    if source == "game_capture":
        return {"capture_mode": "window", "window": WORKLOAD_WINDOW, "priority": 1, "capture_cursor": False}
    if source == "window_capture":
        return {"window": WORKLOAD_WINDOW, "priority": 1, "method": 2, "cursor": False, "client_area": True}
    return {"monitor_id": monitor_id, "capture_cursor": False}


def scene_collection(source: str, monitor_id: str) -> dict:
    capture = {"name": "Capture", "id": source, "versioned_id": source, "settings": source_settings(source, monitor_id)}
    item = {"name": "Capture", "id": 1, "visible": True, "pos": {"x": 0, "y": 0}, "scale": {"x": 1, "y": 1}, "align": 5}
    scene = {"name": "Scene", "id": "scene", "versioned_id": "scene", "settings": {"id_counter": 1, "items": [item]}}
    return {
        "name": "Bench",
        "current_scene": "Scene",
        "current_program_scene": "Scene",
        "scene_order": [{"name": "Scene"}],
        "sources": [capture, scene],
    }


def ini(sections: dict) -> str:
    return "".join(
        f"[{name}]\n" + "".join(f"{key}={value}\n" for key, value in values.items()) + "\n"
        for name, values in sections.items()
    )


def profile_ini(recordings: Path) -> str:
    video = {"BaseCX": 1920, "BaseCY": 1080, "OutputCX": 1920, "OutputCY": 1080, "FPSType": 0, "FPSCommon": RECORD_FPS}
    adv = {
        "RecType": "Standard",
        "RecFilePath": recordings.as_posix(),
        "RecFormat2": "mkv",
        "RecEncoder": "h264_texture_amf",
        "RecTracks": 1,
        "RecRB": "false",
    }
    return ini({"General": {"Name": "Bench"}, "Video": video, "Output": {"Mode": "Advanced"}, "AdvOut": adv})


def monitor_id(work: Path) -> str:
    command = [str(work / "capture_workload.exe"), "--monitor-id"]
    return subprocess.run(command, capture_output=True, text=True, check=True).stdout.strip()


def write_config(recorder: str, source: str, work: Path, recordings: Path) -> Path:
    """Replace the recorder's portable config with the benchmark profile; returns its log folder."""
    root = work / recorder
    shutil.rmtree(root / "config", ignore_errors=True)
    config = root / "config" / ("obs-studio" if recorder == "obs" else "PlayTape")
    general = {"FirstRun": "true", "LastVersion": 553648129, "EnableAutoUpdates": "false", "ConfirmOnExit": "false"}
    basic = {"Profile": "Bench", "ProfileDir": "Bench", "SceneCollection": "Bench", "SceneCollectionFile": "Bench"}
    user = ini({"General": general, "Basic": basic, "BasicWindow": {"PreviewEnabled": "false"}})
    files = {
        "global.ini": ini({"General": general}),
        "user.ini": user,
        "basic/profiles/Bench/basic.ini": profile_ini(recordings),
        "basic/profiles/Bench/recordEncoder.json": json.dumps(ENCODER),
        "basic/scenes/Bench.json": json.dumps(scene_collection(source, monitor_id(work))),
    }
    if recorder == "playtape":
        off = ["game_discovery_enabled", "auto_replay_buffer", "minimize_to_tray_on_close", "notifications_enabled",
               "ingame_toast_enabled", "sound_on_save", "sound_on_error", "update_check_on_start"]
        core = dict.fromkeys(off, False) | dict.fromkeys(
            ["first_run_completed", "close_action_prompted", "migrated_obs_defaults_v1", "start_minimized_to_tray"], True
        )
        core["recordings_path"] = recordings.as_posix()
        files["plugin_config/playtape-core/config.json"] = json.dumps(core)
    for relative, text in files.items():
        path = config / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    return config / "logs"


def start_recorder(recorder: str, root: Path) -> subprocess.Popen:
    binary = root / "bin" / "64bit" / ("obs64.exe" if recorder == "obs" else "PlayTape.exe")
    flags = ["--portable", "--multi", "--startrecording", "--disable-updater", "--disable-shutdown-check",
             "--minimize-to-tray", "--collection", "Bench", "--profile", "Bench"]
    return subprocess.Popen([str(binary), *flags], cwd=binary.parent)


def close_windows(pid: int) -> None:
    """Ask the process we started to quit, the same way its close button does (WM_CLOSE)."""
    user32 = ctypes.windll.user32

    def visit(window, _):
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(window, ctypes.byref(owner))
        if owner.value == pid and user32.GetWindowTextLengthW(window):
            user32.PostMessageW(window, 0x0010, 0, 0)
        return True

    user32.EnumWindows(ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)(visit), 0)


def stop_recorder(process: subprocess.Popen) -> bool:
    for _ in range(3):
        close_windows(process.pid)
        try:
            process.wait(timeout=20)
            return True
        except subprocess.TimeoutExpired:
            pass
    process.kill()
    process.wait()
    return False


def cpu_seconds(process: subprocess.Popen) -> float:
    times = [wintypes.FILETIME() for _ in range(4)]
    ctypes.windll.kernel32.GetProcessTimes(int(process._handle), *[ctypes.byref(t) for t in times])
    return sum((t.dwHighDateTime << 32 | t.dwLowDateTime) for t in times[2:]) / 1e7


def working_set_mb(process: subprocess.Popen) -> float:
    class Counters(ctypes.Structure):
        _fields_ = [("cb", wintypes.DWORD), ("faults", wintypes.DWORD)] + [
            (f"size{index}", ctypes.c_size_t) for index in range(8)
        ]

    counters = Counters(cb=ctypes.sizeof(Counters))
    ctypes.windll.psapi.GetProcessMemoryInfo(int(process._handle), ctypes.byref(counters), counters.cb)
    return counters.size1 / 2**20


def resource_usage(recorder: subprocess.Popen, workload: subprocess.Popen, options, work: Path) -> dict:
    """CPU, RAM and GPU of the recorder over the measured part of the workload run."""
    time.sleep(options.warmup)
    sample_file = work / "gpu-samples.jsonl"
    with sample_file.open("w") as out:
        script = SAMPLER.format(pid=recorder.pid)
        sampler = subprocess.Popen(["pwsh", "-NoProfile", "-Command", script], stdout=out, stderr=subprocess.DEVNULL)
        start, cpu_start = time.monotonic(), cpu_seconds(recorder)
        time.sleep(options.seconds - 3)
        cpu = (cpu_seconds(recorder) - cpu_start) / (time.monotonic() - start)
        ram = working_set_mb(recorder)
        sampler.kill()
        sampler.wait()
    workload.wait(timeout=60)
    return {"cpu_cores": round(cpu, 3), "ram_mb": round(ram), **gpu_summary(sample_file.read_text().splitlines())}


def mean_of(samples: list[dict], value) -> float:
    return statistics.mean(value(sample) or 0 for sample in samples)


def gpu_summary(lines: list[str]) -> dict:
    samples = [json.loads(line) for line in lines if line.startswith("{") and line.endswith("}")]
    if not samples:
        return {}
    engines = sorted({name for sample in samples for name in sample["gpu"]})
    gpu = {name: round(mean_of(samples, lambda s: s["gpu"].get(name)), 1) for name in engines}
    return {
        "gpu": {name: value for name, value in gpu.items() if value},
        "vram_mb": round(mean_of(samples, lambda s: s["vram"]) / 2**20),
    }


def frame_numbers(pixels: bytes) -> list[int]:
    """One frame number per 32-byte row: each byte is one bit block of the workload's counter."""
    return [
        sum(1 << bit for bit in range(32) if pixels[start + bit] > 127)
        for start in range(0, len(pixels) - 31, 32)
    ]


def pacing(numbers: list[int], warmup: float, seconds: float) -> dict:
    """Duplicated and uneven frames in the measured part of a recording."""
    first = next((index for index, number in enumerate(numbers) if number), None)
    if first is None:
        return {"picture": False}
    begin = first + int(warmup * RECORD_FPS)
    end = numbers.index(max(numbers)) + 1  # what follows the workload exit is not capture pacing
    window = numbers[begin : min(end, begin + int((seconds - 1) * RECORD_FPS))]
    steps = [b - a for a, b in zip(window, window[1:])]
    if not steps:
        return {"picture": False}
    typical = statistics.median(steps)
    return {
        "picture": True,
        "recorded_frames": len(window),
        "duplicate_pct": round(100 * sum(step == 0 for step in steps) / len(steps), 3),
        "uneven_pct": round(100 * sum(step > 2 * typical or step < 0 for step in steps) / len(steps), 3),
    }


def read_recording(path: Path, ffmpeg: Path, warmup: float, seconds: float) -> dict:
    command = [str(ffmpeg), "-v", "error", "-i", str(path), "-vf", "crop=256:16:0:0,scale=32:1:flags=area",
               "-f", "rawvideo", "-pix_fmt", "gray", "-"]
    pixels = subprocess.run(command, capture_output=True, check=True).stdout
    return {"size_mb": round(path.stat().st_size / 2**20), **pacing(frame_numbers(pixels), warmup, seconds)}


def log_counts(logs: Path) -> dict:
    text = "".join(path.read_text(encoding="utf-8", errors="replace") for path in logs.glob("*.txt"))
    found = {name: re.search(pattern, text) for name, pattern in LOG_COUNTS.items()}
    counts = {name: int(match.group(1)) if match else 0 for name, match in found.items()}
    counts["encoder_seen"] = "[texture-amf-h264" in text
    return counts


def run_workload(work: Path, options, cap: int) -> tuple[subprocess.Popen, Path]:
    result = work / "workload.json"
    result.unlink(missing_ok=True)
    command = [str(work / "capture_workload.exe"), "--seconds", str(options.seconds), "--warmup",
               str(options.warmup), "--cap", str(cap), "--load", str(options.load), "--out", str(result)]
    return subprocess.Popen(command), result


def measure(scenario: str, cap: int, options, work: Path) -> dict:
    recorder_name, source = SCENARIOS[scenario]
    if recorder_name is None:
        workload, result = run_workload(work, options, cap)
        resource_usage(workload, workload, options, work)  # same sampling load as the recorder runs
        return json.loads(result.read_text())
    recordings = work / "recordings"
    shutil.rmtree(recordings, ignore_errors=True)
    recordings.mkdir()
    logs = write_config(recorder_name, source, work, recordings)
    recorder = start_recorder(recorder_name, work / recorder_name)
    try:
        time.sleep(options.settle)
        workload, result = run_workload(work, options, cap)
        usage = resource_usage(recorder, workload, options, work)
    finally:
        closed = stop_recorder(recorder)
    files = list(recordings.glob("*.mkv"))
    ffmpeg = work / "playtape" / "bin" / "64bit" / "ffmpeg.exe"
    video = read_recording(files[0], ffmpeg, options.warmup, options.seconds) if files else {"picture": False}
    return json.loads(result.read_text()) | usage | video | log_counts(logs) | {"clean_exit": closed}


def parse_arguments() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--seconds", type=float, default=45)
    parser.add_argument("--warmup", type=float, default=10)
    parser.add_argument("--settle", type=float, default=12, help="seconds for the recorder to start")
    parser.add_argument("--load", type=int, default=2500, help="shader loop iterations of the workload")
    parser.add_argument("--caps", type=int, nargs="+", default=[0, 144], help="workload FPS limits, 0 = none")
    parser.add_argument("--scenarios", nargs="+", default=list(SCENARIOS), choices=list(SCENARIOS))
    parser.add_argument("--keep-recordings", action="store_true")
    return parser.parse_args()


def series(options: argparse.Namespace):
    """(run, cap, scenario) in order; scenarios rotate between runs so none is always first."""
    for run in range(options.runs):
        shift = run % len(options.scenarios)
        order = options.scenarios[shift:] + options.scenarios[:shift]
        yield from ((run, cap, scenario) for cap in options.caps for scenario in order)


def main() -> int:
    options = parse_arguments()
    work = options.work.resolve()
    for run, cap, scenario in series(options):
        row = {"scenario": scenario, "cap": cap, "run": run} | measure(scenario, cap, options, work)
        with (work / "results.jsonl").open("a", encoding="utf-8") as out:
            out.write(json.dumps(row) + "\n")
        print(json.dumps(row), flush=True)
        if row["aborted"]:
            print("Aborted in the workload window; stopping.")
            return 1
    if not options.keep_recordings:
        shutil.rmtree(work / "recordings", ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
