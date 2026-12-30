#!/usr/bin/env python3
"""P5.3 按秒采样 aiwatch_ui 及各线程。主动上下文切换次数不等于唤醒次数。"""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import time

import p5_baseline as base


def read_thread(task):
    stat = (task / "stat").read_text()
    name, tail = stat.split("(", 1)[1].rsplit(")", 1)
    fields = tail.split()
    switches = {}
    for line in (task / "status").read_text().splitlines():
        if "_ctxt_switches:" in line:
            key, value = line.split(":")
            switches[key] = int(value)
    try:
        runtime = int((task / "schedstat").read_text().split()[0])
    except (FileNotFoundError, PermissionError, IndexError, ValueError):
        runtime = None
    # 使用 TID 和启动时刻区分同一编号的不同线程。
    return f"{task.name}:{fields[19]}", dict(
        tid=int(task.name), name=name, ticks=int(fields[11]) + int(fields[12]),
        runtime_ns=runtime, voluntary=switches["voluntary_ctxt_switches"],
        involuntary=switches["nonvoluntary_ctxt_switches"])


def snapshot(proc):
    app = base.read_sample(proc)
    tasks = {}
    for task in (proc / "task").iterdir():
        try:
            key, data = read_thread(task)
        except (FileNotFoundError, ProcessLookupError):
            continue  # 枚举后线程恰好退出。
        tasks[key] = data
    if f"{proc.name}:{app['start']}" not in tasks:
        raise RuntimeError("GUI thread changed or unreadable, repeat scene")
    return app, tasks


def thread_interval(a, b, dt, hz, pid):
    rows = {}
    changed = a.keys() != b.keys()
    for key in sorted(a.keys() & b.keys()):
        prev, cur = a[key], b[key]
        if any(cur[k] < prev[k] for k in ("ticks", "voluntary", "involuntary")):
            changed = True
            continue
        ta, tb = prev["runtime_ns"], cur["runtime_ns"]
        # 某些内核只暴露全零 schedstat。无有效纳秒计数时退回 USER_HZ。
        precise = ta is not None and tb is not None and 0 <= ta <= tb and tb > 0
        cpu_s = (tb - ta) / 1e9 if precise else (cur["ticks"] - prev["ticks"]) / hz
        rows[key] = dict(tid=cur["tid"], name=cur["name"], is_gui=cur["tid"] == pid,
                         source="schedstat" if precise else "ticks", dt_s=dt,
                         cpu_pct=100 * cpu_s / dt,
                         voluntary_s=(cur["voluntary"] - prev["voluntary"]) / dt,
                         involuntary_s=(cur["involuntary"] - prev["involuntary"]) / dt)
    return dict(changed=changed, added=sorted(b.keys() - a.keys()),
                removed=sorted(a.keys() - b.keys()), threads=rows)


def summarize_threads(samples):
    grouped = {}
    for sample in samples:
        for key, row in sample["threads"].items():
            grouped.setdefault(key, []).append(row)
    result = {}
    for key, rows in grouped.items():
        stats = base.summarize([{k: r[k] for k in ("cpu_pct", "voluntary_s", "involuntary_s")}
                                for r in rows])
        result[key] = dict(tid=rows[-1]["tid"], name=rows[-1]["name"], is_gui=rows[-1]["is_gui"],
                           samples=len(rows), elapsed_s=sum(r["dt_s"] for r in rows),
                           source="+".join(sorted({r["source"] for r in rows})), **stats)
    return result


def sample(proc, seconds, rounds, hz):
    rows, threads = [], []
    before = time.process_time()
    prev, old = snapshot(proc)
    start = prev["t"]
    for n in range(1, seconds * rounds + 1):
        time.sleep(max(0, (start + n * 10**9 - time.monotonic_ns()) / 1e9))
        cur, new = snapshot(proc)
        row = base.interval(prev, cur, hz)
        if not 0.75 <= row["dt_s"] <= 1.25:
            raise RuntimeError("Sampling deadline missed, repeat scene")
        t = thread_interval(old, new, row["dt_s"], hz, int(proc.name))
        t["changed"] |= len(old) != prev["threads"] or len(new) != cur["threads"]
        rows.append(row)
        threads.append(t)
        prev, old = cur, new
    span = (prev["t"] - start) / 1e9
    cost = 100 * (time.process_time() - before) / span
    starts = range(0, len(rows), seconds)
    return dict(interval_s=1, window_s=seconds, elapsed_s=span, observer_cpu_pct=cost,
                samples=rows, summary=base.summarize(rows), thread_samples=threads,
                windows=[base.summarize(rows[i:i + seconds]) for i in starts],
                thread_windows=[summarize_threads(threads[i:i + seconds]) for i in starts],
                threads_changed=any(t["changed"] for t in threads),
                thread_summary=summarize_threads(threads))


def digest(path):
    try:
        return hashlib.sha256(path.read_bytes()).hexdigest()
    except PermissionError:
        return None


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("scene", choices=base.SCENES)
    ap.add_argument("--pid", type=int)
    ap.add_argument("--seconds", type=int, default=30)
    ap.add_argument("--rounds", type=int, default=3)
    ap.add_argument("--delay", type=int, default=5)
    ap.add_argument("--out", type=Path, default=Path("build/p53"))
    opt = ap.parse_args()
    if not (1 <= opt.seconds <= 1800 and 1 <= opt.rounds <= 10 and 0 <= opt.delay <= 600):
        ap.error("seconds 1-1800, rounds 1-10, delay 0-600")
    pid = base.service_pid() if opt.pid is None else opt.pid
    proc = Path("/proc") / str(pid)
    hz = os.sysconf("SC_CLK_TCK")
    exe = base.INSTALLED if opt.pid is None else proc / "exe"
    sha = digest(exe)
    opt.out.mkdir(parents=True, exist_ok=True)
    print(f"Scene={opt.scene} PID={pid} windows={opt.rounds}x{opt.seconds}s delay={opt.delay}s", flush=True)
    time.sleep(opt.delay)
    stamp = datetime.datetime.now().astimezone()
    data = sample(proc, opt.seconds, opt.rounds, hz)
    if (opt.pid is None and pid != base.service_pid()) or digest(exe) != sha:
        raise RuntimeError("Service or image changed, repeat scene")
    data.update(scene=opt.scene, started=stamp.isoformat(), label_source="operator", pid=pid,
                ticks_per_s=hz, image_sha256=sha, image_path=str(exe), logical_cpus=os.cpu_count())
    path = opt.out / f"{opt.scene}-{stamp:%Y%m%d-%H%M%S}-{pid}.json"
    with path.open("x") as out:
        json.dump(data, out, indent=2)
        out.write("\n")
    for i, s in enumerate(data["windows"], 1):
        print(f"#{i} CPU {s['app_cpu_pct']['mean']:.2f}%  RSS {s['rss_mib']['mean']:.2f} MiB"
              f"  GUI voluntary {s['gui_voluntary_s']['mean']:.1f}/s")
    for row in data["thread_summary"].values():
        name = "GUI" if row["is_gui"] else row["name"]
        print(f"{row['tid']} {name} CPU {row['cpu_pct']['mean']:.3f}% ({row['source']})"
              f"  voluntary {row['voluntary_s']['mean']:.1f}/s  n={row['samples']}")
    print(f"Threads changed={data['threads_changed']}  observer={data['observer_cpu_pct']:.3f}%  {path}")


if __name__ == "__main__":
    main()
