#!/usr/bin/env python3
"""From the project root run python3 scripts/p5_guide.py."""
import datetime
import json
from pathlib import Path
import subprocess
import sys

SCENES = [
    ("watchface", 10, "点亮屏幕，停在表盘，马上按回车。", "保持亮屏，静置不动。"),
    ("apps", 20, "设 30 或 60 秒熄屏，进入星轨菜单等展开完成，马上按回车。", "保持亮屏静置，本次记录不与旧版 Apps 滑动场景混用。"),
    ("stats", 20, "进入 Stats，停在 Today。", "每两秒切换一次统计视图，不修改目标。"),
    ("health", 30, "进入 Health，放好手指，开始测量。", "手指保持稳定，停留在 Health。"),
]


def main():
    dest = Path("build/p5") / datetime.datetime.now().strftime("guided-%Y%m%d-%H%M%S")
    dest.mkdir(parents=True, exist_ok=False)
    sampler = Path(__file__).resolve().with_name("p5_baseline.py")
    for i, (label, seconds, prepare, action) in enumerate(SCENES, 1):
        print(f"\n【{i}/{len(SCENES)}】{label} · {seconds} 秒  {prepare}")
        print("计时期间：" + action)
        if input("准备好按回车开始，跳过请输 s 再回车 > ").strip().lower() == "s":
            continue
        print(f"采集中 {seconds} 秒，{action}", flush=True)
        res = subprocess.run([sys.executable, "-B", "-u", str(sampler), label,
                              "--delay", "0", "--seconds", str(seconds), "--out", str(dest)],
                             capture_output=True, text=True)
        if res.returncode:
            print("未采到有效数据：", res.stderr.strip().splitlines()[-1:])
            continue
        data = json.loads(next(dest.glob(label + "-*.json")).read_text())
        print(f"完成 {label}，平均 CPU {data['summary']['app_cpu_pct']['mean']:.2f}%")
    print("采样结束，可以移开手指、正常使用手表了。", dest)
    return dest


if __name__ == "__main__":
    main()
