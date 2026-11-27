#!/usr/bin/env python3
"""Check PlayTape locale consistency (works on Linux/macOS/Windows).

Collects keys used in plugins/playtape-core sources via tr_text("..."),
obs_module_text("..."), text("...") and tr("..."), and compares them with
data/locale/en-US.ini and pl-PL.ini.

Exit code 1 when a used key is missing in EN or PL, when EN and PL key sets differ, or when a
file defines the same key twice (T-05b: OBS silently keeps only one of the values).
Unused keys are only reported (they may be built dynamically).
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent / "plugins" / "playtape-core"
LOCALE = ROOT / "data" / "locale"
CALL = re.compile(r'\b(?:tr_text|obs_module_text|text|tr)\(\s*"(PlayTape\.[A-Za-z0-9_.]+)"')
INI = re.compile(r'^\s*(PlayTape\.[A-Za-z0-9_.]+)\s*=', re.M)


def ini_keys(path):
    return set(INI.findall(path.read_text(encoding="utf-8")))


def duplicate_keys(path):
    seen, dups = set(), set()
    for key in INI.findall(path.read_text(encoding="utf-8")):
        (dups if key in seen else seen).add(key)
    return dups


def main():
    used = set()
    for p in ROOT.rglob("*"):
        if p.suffix in (".cpp", ".hpp") and "tests" not in p.parts:
            used |= set(CALL.findall(p.read_text(encoding="utf-8", errors="replace")))
    en = ini_keys(LOCALE / "en-US.ini")
    pl = ini_keys(LOCALE / "pl-PL.ini")

    sections = [
        ("Used in code, missing in en-US.ini", sorted(used - en), True),
        ("Used in code, missing in pl-PL.ini", sorted(used - pl), True),
        ("In en-US.ini but not pl-PL.ini", sorted(en - pl), True),
        ("In pl-PL.ini but not en-US.ini", sorted(pl - en), True),
        ("Duplicated in en-US.ini", sorted(duplicate_keys(LOCALE / "en-US.ini")), True),
        ("Duplicated in pl-PL.ini", sorted(duplicate_keys(LOCALE / "pl-PL.ini")), True),
        ("Unused in code (info only)", sorted((en | pl) - used), False),
    ]
    bad = False
    for title, keys, fatal in sections:
        print(f"{title}: {len(keys)}")
        for k in keys:
            print(f"  {k}")
        bad |= fatal and bool(keys)
    print("FAIL" if bad else "OK")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
