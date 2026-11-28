#!/usr/bin/env python3
"""Check PlayTape locale consistency (works on Linux/macOS/Windows).

Collects keys used in plugins/playtape-core sources via tr_text("..."),
obs_module_text("..."), text("...") and tr("..."), and compares them with
data/locale/en-US.ini and pl-PL.ini.

Exit code 1 when a used key is missing in EN or PL, when EN and PL key sets differ, or when a
file defines the same key twice (T-05b: OBS silently keeps only one of the values).
Unused keys are only reported (they may be built dynamically).

--strict (I-01): also lists C++ string literals with Polish letters that are not a tr_text()/
obs_module_text() fallback, a Logger/blog message, a fallback next to its "PlayTape.*" key, or
dev-only demo code (#ifdef PLAYTAPE_DEV_TOOLS, functions named *simulate*/*demo*). Fails when any
are found. --strict-report lists them without failing.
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


PL_CHARS = re.compile(r"[\u0105\u0107\u0119\u0142\u0144\u00f3\u015b\u017a\u017c"
                      r"\u0104\u0106\u0118\u0141\u0143\u00d3\u015a\u0179\u017b]")
ALLOWED_BEFORE = re.compile(
    r'(?:tr_text|core_text|core_text_arg|obs_module_text)\(\s*"PlayTape[^"]*"\s*,\s*(?:"(?:[^"\\]|\\.)*"\s*)*$'
    r'|"PlayTape\.[A-Za-z0-9_.]+"\s*,\s*$'
    r'|static const char \*\w*fallback\w*\[\]\s*=\s*\{[^;]*$'
    r'|(?<![A-Za-z_])fallback\s*=\s*$'
    r'|Logger::\w+\([^;]*$|blog\([^;]*$', re.S)
FUNC_DEF = re.compile(r'^[A-Za-z][^\n;]*::(\w+)\([^\n]*$', re.M)


def cpp_literals(src):
    """(offset, text) of string literals outside comments."""
    i, n = 0, len(src)
    while i < n:
        if src.startswith("//", i):
            i = src.find("\n", i)
            if i < 0:
                return
            continue
        if src.startswith("/*", i):
            j = src.find("*/", i + 2)
            i = n if j < 0 else j + 2
            continue
        c = src[i]
        if c == "'" or c == '"':
            j = i + 1
            while j < n and src[j] != c:
                j += 2 if src[j] == "\\" else 1
            if c == '"':
                yield i, src[i + 1:j]
            i = j + 1
            continue
        i += 1


def dev_only(src, off):
    before = src[:off]
    if before.rfind("#ifdef PLAYTAPE_DEV_TOOLS") > before.rfind("#endif"):
        return True
    funcs = list(FUNC_DEF.finditer(before))
    return bool(funcs) and re.search(r"simulate|demo", funcs[-1].group(1)) is not None


# Developer tools (capture suite, scene cleanup of its synthetic sources). Lines marked
# "PT_DEV_ONLY" are dev-only too; "PT_NO_LOC" marks persisted identifiers / support-report text.
DEV_FILES = {"capture_suite_m4f3.cpp", "composition_doctor.cpp"}


def hardcoded_polish():
    hits = []
    for p in sorted(ROOT.rglob("*")):
        if p.suffix not in (".cpp", ".hpp") or "tests" in p.parts or "logic" in p.parts or p.name in DEV_FILES:
            continue
        src = p.read_text(encoding="utf-8", errors="replace")
        for off, text in cpp_literals(src):
            if not PL_CHARS.search(text) or ALLOWED_BEFORE.search(src[max(0, off - 600):off]) or dev_only(src, off):
                continue
            line_end = src.find("\n", off)
            line = src[src.rfind("\n", 0, off) + 1:line_end if line_end >= 0 else None]
            if "PT_DEV_ONLY" in line or "PT_NO_LOC" in line:
                continue
            hits.append(f"{p.relative_to(ROOT)}:{src.count(chr(10), 0, off) + 1}: {text[:60]}")
    return hits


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
    if "--strict" in sys.argv or "--strict-report" in sys.argv:
        sections.append(("Hardcoded Polish UI text (I-01)", hardcoded_polish(), "--strict" in sys.argv))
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
