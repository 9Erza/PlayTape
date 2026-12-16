#!/usr/bin/env python3
"""Tests for check_injection.py: python -I scripts/test_check_injection.py"""

import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_injection import imported_names, scan  # noqa: E402


def pe_importing(function: str) -> bytes:
    """The smallest 64-bit PE image with one imported function."""
    rva, raw = 0x1000, 0x200
    section = bytearray(0x200)
    struct.pack_into("<I12xI", section, 0, rva + 0x40, rva + 0x60)  # descriptor: names table, DLL name
    struct.pack_into("<Q", section, 0x40, rva + 0x80)
    section[0x60:0x6D] = b"KERNEL32.dll\0"
    section[0x82 : 0x82 + len(function) + 1] = function.encode() + b"\0"
    image = bytearray(raw)
    image[:2] = b"MZ"
    struct.pack_into("<I", image, 0x3C, 0x40)
    image[0x40:0x44] = b"PE\0\0"
    struct.pack_into("<HH12xH", image, 0x44, 0x8664, 1, 240)
    optional = 0x40 + 24
    struct.pack_into("<H", image, optional, 0x20B)
    struct.pack_into("<I", image, optional + 112 + 8, rva)  # import directory
    struct.pack_into("<4I", image, optional + 240 + 8, 0x200, rva, 0x200, raw)
    return bytes(image + section)


class CheckInjectionTest(unittest.TestCase):
    def findings(self, files: dict[str, bytes]) -> list[str]:
        with tempfile.TemporaryDirectory() as folder:
            for name, data in files.items():
                path = Path(folder) / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
            return scan(Path(folder))

    def test_clean_package(self):
        self.assertEqual(self.findings({"bin/app.exe": pe_importing("OpenProcess"), "readme.md": b"x"}), [])

    def test_reads_import_table(self):
        self.assertEqual(imported_names(pe_importing("CreateRemoteThread")), {"CreateRemoteThread"})

    def test_removed_components_by_name(self):
        findings = self.findings({"data/graphics-hook64.dll": b"", "data/obs-vulkan64.json": b"{}"})
        self.assertEqual(len(findings), 2)

    def test_forbidden_import(self):
        findings = self.findings({"core/plugin.dll": pe_importing("WriteProcessMemory")})
        self.assertEqual(findings, ["core/plugin.dll: imports WriteProcessMemory"])

    def test_allowed_import_is_per_file(self):
        self.assertEqual(self.findings({"qwindows.dll": pe_importing("SendInput")}), [])
        self.assertEqual(len(self.findings({"other.dll": pe_importing("SendInput")})), 1)

    def test_installed_uninstaller(self):
        self.assertEqual(self.findings({"unins000.exe": pe_importing("SetWindowsHookExW")}), [])
        self.assertEqual(len(self.findings({"unins000.exe": pe_importing("CreateRemoteThread")})), 1)

    def test_debug_privilege_string(self):
        data = pe_importing("OpenProcess") + "SeDebugPrivilege".encode("utf-16-le")
        self.assertEqual(self.findings({"a.exe": data}), ["a.exe: refers to 'SeDebugPrivilege'"])


if __name__ == "__main__":
    unittest.main()
