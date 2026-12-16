#!/usr/bin/env python3
"""Tests for the pure parts of measure_capture.py: python -I scripts/bench/test_measure_capture.py"""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from measure_capture import frame_numbers, pacing  # noqa: E402


def row(number: int) -> bytes:
    return bytes(235 if number >> bit & 1 else 16 for bit in range(32))


class PacingTest(unittest.TestCase):
    def test_reads_frame_numbers(self):
        self.assertEqual(frame_numbers(row(0) + row(5) + row(70000)), [0, 5, 70000])

    def test_counts_duplicates_and_gaps_after_warmup(self):
        steady = list(range(1, 601, 2))
        steady[200] = steady[199]  # one duplicated frame, then a double step
        result = pacing([0] * 30 + steady, warmup=1, seconds=4)
        self.assertEqual(result["recorded_frames"], 180)
        self.assertEqual(result["duplicate_pct"], round(100 / 179, 3))
        self.assertEqual(result["uneven_pct"], 0)

    def test_black_recording_has_no_picture(self):
        self.assertEqual(pacing([0] * 600, warmup=1, seconds=4), {"picture": False})


if __name__ == "__main__":
    unittest.main()
