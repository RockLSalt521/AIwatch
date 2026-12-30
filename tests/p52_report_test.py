#!/usr/bin/env python3
"""以合成时间验证 P5.2 报告，测试不依赖 LVGL 或实际硬件。"""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from p52_report import analyze


def frame(scene, gesture, ms, x=-1, press=0, move=0, nav=0):
    return (f"P52,{scene},{gesture},{ms * 1000},30000,5000,23000,21000,43,34560,5,"
            f"{x},{press},{move},{nav}")


def end(n):
    return f"P52_END,{n},0,0,100,250000,55000"


class ReportTest(unittest.TestCase):
    def test_gesture_timing(self):
        r = analyze([
            "startup", frame("home", 0, 30), frame("apps", 1, 200, nav=90000),
            frame("apps", 2, 300, 10, 67000, 42000), frame("apps", 2, 340, 15),
            frame("apps", 2, 420, 180), frame("apps", 2, 540, 240),
            frame("apps", 3, 3000, 150, 100000, 51000), frame("apps", 3, 3060, 0),
            frame("stats", 4, 4000, nav=44000), frame("stats", 5, 4180, 30),
            end(10), "exit"])
        a = r["apps"]
        self.assertEqual((a["frames"], a["gestures"], a["intervals"]), (6, 2, 4))
        self.assertAlmostEqual(a["fps"], 4 / .3)
        self.assertEqual((a["p95_ms"], a["over_80ms"]), (120, 1))
        self.assertEqual((a["press_n"], a["press_p95_ms"], a["move_p95_ms"]), (2, 100, 51))
        self.assertEqual((a["frame_ms"], a["lcd_ms"], a["writes"]), (30, 23, 43))
        self.assertEqual((r["nav"]["nav_n"], r["nav"]["nav_p95_ms"]), (2, 90))
        self.assertEqual(r["home"]["frames"], 0)
        self.assertEqual(r["summary"]["handler_mean_us"], 2500)
        self.assertIsNone(r["stats"]["fps"])
        self.assertIsNone(r["stats"]["move_p95_ms"])

    def test_no_transfer(self):
        idle = frame("apps", 1, 500, 30).replace(",34560,", ",0,")
        r = analyze([frame("home", 0, 10), frame("home", 0, 200),
                     frame("apps", 1, 450, 10), idle, frame("apps", 1, 550, 90), end(5)])
        self.assertEqual(r["summary"]["no_transfer"], 1)
        self.assertEqual(r["home"]["frames"], 1)
        self.assertEqual(r["apps"]["frames"], 2)
        self.assertEqual(r["apps"]["fps"], 10)

    def test_nearest_rank(self):
        ts = list(range(100, 300, 10)) + [410]
        r = analyze([frame("stats", 1, t, i) for i, t in enumerate(ts)] + [end(21)])
        self.assertEqual(r["stats"]["p95_ms"], 10)
        self.assertEqual(r["stats"]["over_80ms"], 1)

    def test_bad_log(self):
        row = frame("home", 0, 10)
        for log in ([row], [end(0)], [row, end(2)], [row, end(1), row],
                    [row, end(1), end(1)], ["P52,apps,1", end(1)], [row, row, end(2)],
                    [row, "P52_END,1,0,1,3,4,5"], [row, "P52_END,1,1,0,3,4,5"]):
            with self.subTest(log=log), self.assertRaises(ValueError):
                analyze(log)


if __name__ == "__main__":
    unittest.main()
