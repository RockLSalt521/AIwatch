#!/usr/bin/env python3
"""AIWatch P5: sample one manually selected scene from procfs, without root.
Example: python3 scripts/p5_baseline.py sleep --seconds 30 --rounds 3
"""
import argparse
import datetime
import hashlib
import json
import math
import os
from pathlib import Path
import statistics
import subprocess
import time

UNIT = "aiwatch-ui.service"
INSTALLED = Path("/usr/local/bin/aiwatch_ui")
SCENES = ["sleep", "watchface", "apps", "stats", "health", "unclassified"]


def command(*args):
    return subprocess.check_output(args, text=True).strip()


def service_pid():
    pid = int(command("systemctl", "show", "-p", "MainPID", "--value", UNIT))
    if pid <= 0:
        raise RuntimeError("No running service, use --pid for a foreground instance")
    return pid


def read_sample(proc):
    # Linux proc(5): stat fields 14, 15, 20, 22 and 24. comm may contain spaces.
    rec = (proc / "stat").read_text()
    fields = rec.rsplit(")", 1)[1].split()
    if rec[rec.index("(") + 1:rec.rindex(")")] != "aiwatch_ui":
        raise RuntimeError("PID is not aiwatch_ui")
    cpu = list(map(int, Path("/proc/stat").read_text().splitlines()[0].split()[1:9]))
    mem = {}
    for line in Path("/proc/meminfo").read_text().splitlines():
        key, value = line.split(":", 1)
        if key in ("MemAvailable", "MemTotal"):
            mem[key] = int(value.split()[0])
    # Context switches below are for the GUI thread only, not all app workers.
    main = {}
    for line in (proc / "status").read_text().splitlines():
        if "_ctxt_switches:" in line:
            key, value = line.split(":")
            main[key] = int(value)
    return dict(t=time.monotonic_ns(), start=int(fields[19]),
                ticks=int(fields[11]) + int(fields[12]), total=sum(cpu),
                idle=cpu[3] + cpu[4], threads=int(fields[17]),
                rss_mib=int(fields[21]) * os.sysconf("SC_PAGE_SIZE") / 1048576,
                ram_used_pct=100 * (1 - mem["MemAvailable"] / mem["MemTotal"]),
                voluntary=main["voluntary_ctxt_switches"],
                involuntary=main["nonvoluntary_ctxt_switches"])


def interval(a, b, hz):
    dt = (b["t"] - a["t"]) / 1e9
    total = b["total"] - a["total"]
    idle = b["idle"] - a["idle"]
    if (a["start"] != b["start"] or dt <= 0 or total <= 0 or idle < 0 or
            idle > total or b["ticks"] < a["ticks"]):
        raise RuntimeError("Process or counters changed, discard this run")
    return dict(dt_s=dt, app_cpu_pct=100 * (b["ticks"] - a["ticks"]) / (dt * hz),
                system_cpu_pct=100 * (total - idle) / total, rss_mib=b["rss_mib"],
                ram_used_pct=b["ram_used_pct"], threads=b["threads"],
                gui_voluntary_s=(b["voluntary"] - a["voluntary"]) / dt,
                gui_involuntary_s=(b["involuntary"] - a["involuntary"]) / dt)


def summarize(rows):
    result = {}
    for k in rows[0]:
        xs = sorted(row[k] for row in rows)
        result[k] = dict(mean=statistics.fmean(xs), p95=xs[math.ceil(.95 * len(xs)) - 1],
                         minimum=xs[0], maximum=xs[-1])
    return result


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("scene", choices=SCENES)
    ap.add_argument("--seconds", type=int, default=30)
    ap.add_argument("--rounds", type=int, default=1, help="Contiguous time windows")
    ap.add_argument("--delay", type=int, default=5)
    ap.add_argument("--pid", type=int, help="Explicit foreground aiwatch_ui PID")
    ap.add_argument("--out", type=Path, default=Path("build/p5"))
    opt = ap.parse_args()
    if not (5 <= opt.seconds <= 1800 and 1 <= opt.rounds <= 10 and 0 <= opt.delay <= 600):
        ap.error("seconds: 5-1800, rounds: 1-10, delay: 0-600")
    pid = service_pid() if opt.pid is None else opt.pid
    proc = Path("/proc") / str(pid)
    hz = os.sysconf("SC_CLK_TCK")
    exe = INSTALLED if opt.pid is None else proc / "exe"
    try:
        digest = hashlib.sha256(exe.read_bytes()).hexdigest()
    except PermissionError:
        digest = None
    opt.out.mkdir(parents=True, exist_ok=True)
    print(f"Scene={opt.scene} PID={pid} duration={opt.seconds * opt.rounds}s. Start in {opt.delay}s.")
    time.sleep(opt.delay)
    stamp = datetime.datetime.now().astimezone()
    rows = []
    before = time.process_time()
    prev = read_sample(proc)
    start = prev["t"]
    for n in range(1, opt.seconds * opt.rounds + 1):
        time.sleep(max(0, (start + n * 10**9 - time.monotonic_ns()) / 1e9))
        cur = read_sample(proc)
        row = interval(prev, cur, hz)
        if not 0.75 <= row["dt_s"] <= 1.25:
            raise RuntimeError("Sampling deadline missed. Repeat scene.")
        rows.append(row)
        prev = cur
    span = (prev["t"] - start) / 1e9
    cost = 100 * (time.process_time() - before) / span
    if opt.pid is None and (pid != service_pid() or hashlib.sha256(exe.read_bytes()).hexdigest() != digest):
        raise RuntimeError("Service changed. Repeat scene.")
    windows = [summarize(rows[i:i + opt.seconds]) for i in range(0, len(rows), opt.seconds)]
    summary = summarize(rows)
    data = dict(scene=opt.scene, label_source="operator", started=stamp.isoformat(), pid=pid,
                image_sha256=digest, image_path=str(exe), ticks_per_s=hz, logical_cpus=os.cpu_count(),
                interval_s=1, window_s=opt.seconds, elapsed_s=span, observer_cpu_pct=cost,
                samples=rows, windows=windows, summary=summary)
    name = f"{opt.scene}-{stamp:%Y%m%d-%H%M%S}-{pid}.json"
    with (opt.out / name).open("x") as out:
        json.dump(data, out, indent=2)
        out.write("\n")
    for i, s in enumerate(windows, 1):
        print(f"#{i} CPU {s['app_cpu_pct']['mean']:.2f}%  RSS {s['rss_mib']['mean']:.2f} MiB"
              f"  GUI voluntary {s['gui_voluntary_s']['mean']:.1f}/s")
    for k in ("app_cpu_pct", "system_cpu_pct", "rss_mib", "gui_voluntary_s"):
        v = summary[k]
        print(f"{k}: mean {v['mean']:.3f}  p95 {v['p95']:.3f}  range {v['minimum']:.3f}-{v['maximum']:.3f}")
    print(f"Observer {cost:.3f}% of one core. {span:.2f}s. {opt.out / name}")


if __name__ == "__main__":
    main()
