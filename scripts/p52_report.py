#!/usr/bin/env python3
"""汇总 AIWatch P5.2 完整刷新日志。每个文件对应一次程序运行。"""
import argparse
import json
import math
from pathlib import Path
import statistics

FIELDS = ("gesture end_us frame_us draw_us lcd_us spi_us writes pixels flushes "
          "scroll_x press_us move_us nav_us").split()
TOTALS = "frames dropped errors loops handler_us handler_max_us".split()


def _numbers(keys, values, line):
    try:
        if len(keys) != len(values):
            raise ValueError
        row = dict(zip(keys, map(int, values)))
    except ValueError as exc:
        raise ValueError(f"第 {line} 行字段数量或数值错误") from exc
    if any(v < (-1 if k == "scroll_x" else 0) for k, v in row.items()):
        raise ValueError(f"第 {line} 行有无效负值")
    return row


def _p95(us):
    # 最近秩，与 P5.1 统计口径一致。
    return sorted(us)[math.ceil(len(us) * .95) - 1] / 1000 if us else None


def _mean(rows):
    out = {"frames": len(rows)}
    for key in ("frame_us", "draw_us", "lcd_us", "spi_us", "writes", "pixels", "flushes"):
        scale = 1000 if key.endswith("_us") else 1
        out[key.replace("_us", "_ms")] = statistics.fmean(r[key] for r in rows) / scale if rows else None
    return out


def _latency(rows, name):
    samples = [r[name + "_us"] for r in rows if r[name + "_us"]]
    return {name + "_n": len(samples), name + "_p95_ms": _p95(samples)}


def _scroll(rows):
    # 仅使用同一次手势中相邻位移帧的完成时间。首帧无间隔，保留所有慢帧。
    gaps = [b["end_us"] - a["end_us"] for a, b in zip(rows, rows[1:])
            if a["gesture"] == b["gesture"]]
    return dict(_mean(rows), gestures=len({r["gesture"] for r in rows}),
                intervals=len(gaps), fps=1e6 * len(gaps) / sum(gaps) if gaps else None,
                p95_ms=_p95(gaps), over_80ms=sum(dt > 80000 for dt in gaps),
                **_latency(rows, "press"), **_latency(rows, "move"))


def analyze(lines):
    """读取一次运行的文本行，返回可序列化统计字典。丢帧或记录损坏时抛出 ValueError。"""
    rows = {"apps": [], "stats": [], "home": [], "nav": []}
    summary = None
    count, last_us, last_gesture, skipped = 0, -1, 0, 0
    for line, raw in enumerate(lines, 1):
        tag, *values = raw.strip().split(",")
        if tag not in ("P52", "P52_END"):
            continue
        if summary is not None:
            raise ValueError(f"第 {line} 行出现重复或尾行之后的采样记录")
        if tag == "P52_END":
            summary = _numbers(TOTALS, values, line)
            continue
        if not values or values[0] not in ("apps", "stats", "home", "other"):
            raise ValueError(f"第 {line} 行场景错误")
        scene = values[0]
        r = _numbers(FIELDS, values[1:], line)
        if r["end_us"] <= last_us or r["gesture"] < last_gesture:
            raise ValueError(f"第 {line} 行时间或手势顺序错误")
        last_us, last_gesture = r["end_us"], r["gesture"]
        count += 1
        # 保留原始记录数以校验日志，缓存全部命中的刷新不参与屏幕统计。
        if not r["pixels"]:
            skipped += 1
            continue
        if r["nav_us"]:
            rows["nav"].append(r)
        elif scene == "home" and count > 1:  # 开机首刷尚未点亮背光
            rows["home"].append(r)
        elif scene in ("apps", "stats") and r["scroll_x"] >= 0:
            rows[scene].append(r)

    if summary is None:
        raise ValueError("缺少 P52_END，程序未正常结束或采样未启用")
    if summary["dropped"] or summary["errors"]:
        raise ValueError(f"采样失败，丢弃 {summary['dropped']} 帧，错误 {summary['errors']} 次")
    if count != summary["frames"] or not count:
        raise ValueError(f"帧数无效，读到 {count} 帧，尾行标记 {summary['frames']} 帧")
    summary["no_transfer"] = skipped
    loops = summary["loops"]
    summary["handler_mean_us"] = summary["handler_us"] / loops if loops else None
    return dict(summary=summary, apps=_scroll(rows["apps"]), stats=_scroll(rows["stats"]),
                home=_mean(rows["home"]), nav={**_mean(rows["nav"]), **_latency(rows["nav"], "nav")})


def _show(report):
    def fmt(v):
        return "--" if v is None else f"{v:.2f}"

    s = report["summary"]
    print(f"{report['file']}   {s['frames']} refreshes   {s['no_transfer']} unchanged   handler mean/max "
          f"{fmt(s['handler_mean_us'])}/{s['handler_max_us']} us")
    for key in ("apps", "stats"):
        r = report[key]
        print(f"{key}  {r['gestures']} gestures  {r['frames']} frames  {r['intervals']} intervals  "
              f"{fmt(r['fps'])} FPS  P95 {fmt(r['p95_ms'])} ms  >80ms {r['over_80ms']}")
        if r["frames"]:
            print("  mean ms frame/draw/lcd/spi " +
                  "/".join(fmt(r[k + "_ms"]) for k in ("frame", "draw", "lcd", "spi")))
            print(f"  writes {r['writes']:.1f}  pixels {r['pixels']:.0f}  flushes {r['flushes']:.1f}")
            print(f"  P95 press {fmt(r['press_p95_ms'])} ms (n={r['press_n']})  "
                  f"move {fmt(r['move_p95_ms'])} ms (n={r['move_n']})")
    home, nav = report["home"], report["nav"]
    print(f"home  {home['frames']} frames  mean {fmt(home['frame_ms'])} ms")
    print(f"nav   {nav['nav_n']} changes  release P95 {fmt(nav['nav_p95_ms'])} ms")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--json", action="store_true")
    parser.add_argument("logs", type=Path, nargs="+")
    args = parser.parse_args()
    reports = []
    for path in args.logs:
        try:
            with path.open(encoding="utf-8-sig") as f:
                reports.append({"file": str(path), **analyze(f)})
        except (OSError, ValueError) as exc:
            parser.error(f"{path} · {exc}")
    if args.json:
        print(json.dumps(reports, ensure_ascii=False, indent=2))
    else:
        for report in reports:
            _show(report)


if __name__ == "__main__":
    main()
