#!/usr/bin/env python3
"""模拟 Linux 线程计数，不依赖目标进程或设备。"""
from pathlib import Path
import sys
import unittest
from unittest.mock import MagicMock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
import p53_threads as meter


def thread(tid, ns, ticks=0, switches=2):
    return dict(tid=tid, name="test", runtime_ns=ns, ticks=ticks,
                voluntary=switches, involuntary=1)


class MeterTest(unittest.TestCase):
    def test_proc_fields(self):
        task = MagicMock()
        task.name = "7"
        fields = ["S"] + ["0"] * 20
        fields[11], fields[12], fields[19] = "10", "4", "318"
        task.__truediv__.return_value.read_text.side_effect = [
            "7 (worker) 1) " + " ".join(fields),
            "voluntary_ctxt_switches: 23\nnonvoluntary_ctxt_switches: 7\n",
            PermissionError()]
        key, row = meter.read_thread(task)
        self.assertEqual((key, row["name"], row["ticks"]), ("7:318", "worker) 1", 14))
        self.assertEqual((row["voluntary"], row["involuntary"]), (23, 7))
        self.assertIsNone(row["runtime_ns"])

    def test_cpu_and_reuse(self):
        old = {"7:1": thread(7, 10), "8:3": thread(8, 0), "9:2": thread(9, None)}
        new = {"7:1": thread(7, 250000010, 25, 24), "8:3": thread(8, 0, 4),
               "9:4": thread(9, None)}
        t = meter.thread_interval(old, new, 2, 100, 7)
        self.assertTrue(t["changed"])
        self.assertEqual((t["added"], t["removed"]), (["9:4"], ["9:2"]))
        rows = meter.summarize_threads([t])
        self.assertEqual(set(rows), {"7:1", "8:3"})
        self.assertTrue(rows["7:1"]["is_gui"])
        self.assertEqual(rows["7:1"]["cpu_pct"]["mean"], 12.5)
        self.assertEqual(rows["7:1"]["voluntary_s"]["mean"], 11)
        self.assertEqual(rows["8:3"]["cpu_pct"]["mean"], 2)
        self.assertEqual(rows["8:3"]["source"], "ticks")

    def test_windows_and_restart(self):
        def pair(i, start=1):
            return (dict(t=i * 10**9, start=start, ticks=2*i, total=400*i,
                         idle=300*i, voluntary=100*i, involuntary=i, threads=1,
                         rss_mib=10, ram_used_pct=20),
                    {"7:1": thread(7, i * 20000000, 2*i, 100*i)})
        with patch.object(meter.time, "sleep"), patch.object(meter, "snapshot") as snap:
            snap.side_effect = [pair(i) for i in range(5)]
            data = meter.sample(Path("7"), 2, 2, 100)
            self.assertFalse(data["threads_changed"])
            self.assertEqual(len(data["thread_windows"]), 2)
            self.assertEqual(data["thread_summary"]["7:1"]["samples"], 4)
            self.assertEqual(data["summary"]["gui_voluntary_s"]["mean"], 100)
            self.assertEqual(data["windows"][1]["app_cpu_pct"]["mean"], 2)
            snap.side_effect = [pair(0), pair(1, 2)]
            with self.assertRaises(RuntimeError):
                meter.sample(Path("7"), 1, 1, 100)


if __name__ == "__main__":
    unittest.main()
