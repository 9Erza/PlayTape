#!/usr/bin/env python3
"""UI-03a: ratchet for inline styles in plugins/playtape-core/frontend.

Counts, per category, what makes the UI hard to keep consistent:
  setStyleSheet   calls with a string literal (style the widget in theme/playtape.qss and use set_pt_class)
  hex colors      "#rgb" / "#rrggbb" literals inside .cpp files (colors belong to the theme palette)
  small fonts     font-size below 12 px inside setStyleSheet literals (UI-13 raises them)

The limits live in scripts/ui-styles-limits.json. A count above its limit fails (exit 1); a count below
it prints a reminder to lower the limit, so the numbers only ever go down:  --update  rewrites the file.
"""
import json, re, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FRONTEND = ROOT / "plugins" / "playtape-core" / "frontend"
LIMITS = Path(__file__).resolve().parent / "ui-styles-limits.json"

STYLE_CALL = re.compile(r'setStyleSheet\(\s*(?:[A-Za-z_][\w:]*\([^)]*\)\s*\?\s*)?"')
HEX = re.compile(r'"[^"\n]*#[0-9A-Fa-f]{3,8}\b[^"\n]*"')
SMALL_FONT = re.compile(r'font-size:\s*(\d+)px')


def count_file(path):
    text = path.read_text(encoding="utf-8", errors="replace")
    hexes = sum(len(re.findall(r"#[0-9A-Fa-f]{6}\b|#[0-9A-Fa-f]{3}\b", m)) for m in HEX.findall(text))
    small = sum(1 for m in SMALL_FONT.finditer(text) if int(m.group(1)) < 12)
    return len(STYLE_CALL.findall(text)), hexes, small


def count():
    totals = {"setStyleSheet": 0, "hex_colors": 0, "small_fonts": 0}
    per_file = {}
    for path in sorted(FRONTEND.rglob("*.cpp")):
        counts = count_file(path)
        for key, value in zip(totals, counts):
            totals[key] += value
        if any(counts):
            per_file[path.relative_to(ROOT).as_posix()] = counts
    return totals, per_file


def verdict(value, limit):
    if value > limit:
        return "OVER LIMIT"
    return "OK" if value == limit else f"below limit {limit}: run with --update to lock it in"


def main():
    totals, per_file = count()
    if "--per-file" in sys.argv:
        for name, (calls, hexes, small) in sorted(per_file.items(), key=lambda kv: -kv[1][0]):
            print(f"{calls:4} {hexes:4} {small:4}  {name}")
    limits = totals
    if LIMITS.exists() and "--update" not in sys.argv:
        limits = json.loads(LIMITS.read_text(encoding="utf-8"))
    else:
        LIMITS.write_text(json.dumps(totals, indent=2) + "\n", encoding="utf-8")
        print("limits written:", totals)
    results = {key: verdict(value, limits.get(key, value)) for key, value in totals.items()}
    for key, value in totals.items():
        print(f"{key}: {value} (limit {limits.get(key, value)}) {results[key]}")
    print("total", totals["setStyleSheet"])
    return 1 if "OVER LIMIT" in results.values() else 0


if __name__ == "__main__":
    sys.exit(main())
