#!/usr/bin/env python3
"""I-01k: report-only list of string literals passed straight to UI calls (setText, QLabel, QPushButton,
setToolTip, QString(...).arg, ...) that are not wrapped in tr_text(). check-locale.py --strict only
catches Polish letters; this also finds Polish text without diacritics ("Edytuj", "Anuluj").
The remaining hits are brand names, units and format strings: review new ones, do not add more."""
import re, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent / "plugins" / "playtape-core"
CALL = re.compile(r'(?:setText|setToolTip|setWindowTitle|setPlaceholderText|setSpecialValueText|addItem|QLabel|QPushButton|QCheckBox|QRadioButton|QGroupBox|QAction|showMessage|setSuffix)\(\s*(?:QString\(\s*)?"((?:[^"\\]|\\.)*)"')
QSTR = re.compile(r'QString\(\s*"((?:[^"\\]|\\.)*)"\s*\)\s*\.arg')
WORD = re.compile(r"[A-Za-zÀ-ž]{3,}")
SKIP_FILES = {"capture_suite_m4f3.cpp", "composition_doctor.cpp"}
total = 0
for p in sorted(ROOT.rglob("*.cpp")):
    if "tests" in p.parts or "logic" in p.parts or p.name in SKIP_FILES:
        continue
    lines = p.read_text(encoding="utf-8").splitlines()
    for i, line in enumerate(lines, 1):
        if "PT_DEV_ONLY" in line or "PT_NO_LOC" in line or "Logger::" in line or "blog(" in line:
            continue
        for rx in (CALL, QSTR):
            for m in rx.finditer(line):
                t = m.group(1)
                if not WORD.search(t) or t.startswith(("PlayTape.", "color:", "font", "background", "QWidget", "#", "<img")):
                    continue
                total += 1
                sys.stdout.buffer.write(f"{p.relative_to(ROOT)}:{i}: {t[:90]}\n".encode("utf-8"))
print("total", total)
