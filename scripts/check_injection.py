#!/usr/bin/env python3
"""Fail when a PlayTape build or package could inject into or hook another process.

Usage: python -I scripts/check_injection.py <directory>

Checks every file under the directory:
  * no OBS Game Capture component is present by name;
  * no executable or DLL imports an API that writes into, starts threads in or hooks other processes;
  * no executable or DLL carries the name of a removed component or of SeDebugPrivilege.
Third-party redistributables with a documented own-process use are listed in ALLOWED_IMPORTS.
This is a static check of names and import tables, not a proof about runtime behaviour.
"""

from __future__ import annotations

import fnmatch
import struct
import sys
from pathlib import Path

FORBIDDEN_FILES = ("graphics-hook*", "inject-helper*", "get-graphics-offsets*", "obs-vulkan*.json")
FORBIDDEN_IMPORTS = frozenset(
    "createremotethread createremotethreadex ntcreatethreadex rtlcreateuserthread queueuserapc "
    "writeprocessmemory ntwritevirtualmemory readprocessmemory ntreadvirtualmemory virtualallocex "
    "virtualprotectex setthreadcontext setwindowshookexa setwindowshookexw "
    "sendinput keybd_event mouse_event".split()
)
FORBIDDEN_STRINGS = ("graphics-hook", "inject-helper", "get-graphics-offsets", "SeDebugPrivilege")
# file name pattern -> imports that file may use. Each entry is own-process or own-child use.
ALLOWED_IMPORTS: dict[str, frozenset[str]] = {
    # Detours in frontend/utility/win-dll-blocklist.c: keeps foreign DLLs out of PlayTape itself.
    "playtape.exe": frozenset({"setthreadcontext", "virtualprotectex"}),
    "w32-pthreads.dll": frozenset({"setthreadcontext"}),  # thread cancellation
    "qwindows.dll": frozenset({"sendinput"}),  # Qt platform plugin, its own windows
    "obs-websocket.dll": frozenset({"queueuserapc"}),  # asio, its own threads
    # Chromium's sandbox sets up its own renderer child processes (browser source).
    "libcef.dll": frozenset(
        "createremotethread readprocessmemory writeprocessmemory virtualallocex virtualprotectex "
        "setwindowshookexw sendinput".split()
    ),
    "chrome_elf.dll": frozenset("createremotethread readprocessmemory writeprocessmemory virtualprotectex".split()),
    # Inno Setup's generated uninstaller (not PlayTape code) hooks the windows of its own dialogs.
    "unins0??.exe": frozenset({"setwindowshookexw"}),
}


def _offset(sections: list[tuple[int, int, int]], rva: int) -> int:
    for start, size, raw in sections:
        if start <= rva < start + size:
            return raw + rva - start
    raise ValueError(f"RVA {rva:#x} is outside every section")


def _text(data: bytes, offset: int) -> str:
    return data[offset : data.index(b"\0", offset)].decode("ascii", "replace")


def _thunk_names(data: bytes, sections, rva: int, wide: bool):
    size, ordinal = (8, 1 << 63) if wide else (4, 1 << 31)
    position = _offset(sections, rva)
    while entry := int.from_bytes(data[position : position + size], "little"):
        if not entry & ordinal:
            yield _text(data, _offset(sections, entry & 0x7FFFFFFF) + 2)
        position += size


def _layout(data: bytes):
    """(sections, data directory offset, 64-bit) of a PE image, or None for any other file."""
    if data[:2] != b"MZ":
        return None
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe : pe + 4] != b"PE\0\0":
        return None
    count, optional_size = struct.unpack_from("<H12xH", data, pe + 6)
    optional = pe + 24
    wide = struct.unpack_from("<H", data, optional)[0] == 0x20B
    sections = []
    for index in range(count):
        virtual_size, start, raw_size, raw = struct.unpack_from("<4I", data, optional + optional_size + 40 * index + 8)
        sections.append((start, max(virtual_size, raw_size), raw))
    return sections, optional + (112 if wide else 96), wide


def _descriptors(data: bytes, position: int, size: int):
    while any(data[position : position + size]):
        yield position
        position += size


def imported_names(data: bytes) -> set[str]:
    """Names in the import and delay-import tables of a PE image; empty for anything else."""
    layout = _layout(data)
    if layout is None:
        return set()
    sections, directories, wide = layout
    names: set[str] = set()
    # (directory index, descriptor size, offset of the name table RVA, offset of the fallback RVA)
    for directory, size, table, fallback in ((1, 20, 0, 16), (13, 32, 16, 12)):
        rva = struct.unpack_from("<I", data, directories + 8 * directory)[0]
        if not rva:
            continue
        for position in _descriptors(data, _offset(sections, rva), size):
            thunks = struct.unpack_from("<I", data, position + table)[0]
            thunks = thunks or struct.unpack_from("<I", data, position + fallback)[0]
            names.update(_thunk_names(data, sections, thunks, wide))
    return names


def _allowed(name: str) -> frozenset[str]:
    return frozenset().union(*(apis for pattern, apis in ALLOWED_IMPORTS.items() if fnmatch.fnmatch(name, pattern)))


def binary_findings(name: str, data: bytes) -> list[str]:
    banned = {n for n in imported_names(data) if n.lower() in FORBIDDEN_IMPORTS - _allowed(name)}
    findings = [f"imports {n}" for n in sorted(banned)]
    for text in FORBIDDEN_STRINGS:
        if text.encode() in data or text.encode("utf-16-le") in data:
            findings.append(f"refers to '{text}'")
    return findings


def scan(root: Path) -> list[str]:
    findings = []
    for path in sorted(p for p in root.rglob("*") if p.is_file()):
        name = path.name.lower()
        relative = path.relative_to(root).as_posix()
        if any(fnmatch.fnmatch(name, pattern) for pattern in FORBIDDEN_FILES):
            findings.append(f"{relative}: removed Game Capture component")
        if path.suffix.lower() in (".dll", ".exe", ".pyd"):
            findings += [f"{relative}: {finding}" for finding in binary_findings(name, path.read_bytes())]
    return findings


def main(argv: list[str]) -> int:
    if len(argv) != 2 or not Path(argv[1]).is_dir():
        print(__doc__)
        return 2
    findings = scan(Path(argv[1]))
    for finding in findings:
        print(f"FORBIDDEN {finding}")
    print(f"Injection check: {len(findings)} finding(s) in {argv[1]}")
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
