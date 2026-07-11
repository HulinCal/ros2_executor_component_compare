#!/usr/bin/env python3
"""Measure memory & CPU of the two pipeline variants while they run.

Usage:
    # Terminal 1
    ros2 launch default_pkg default.launch.py
    # Terminal 2
    python3 scripts/measure.py --tag default --match "producer|processor|consumer"

    # Terminal 1
    ros2 launch optimized_pkg optimized.launch.py
    # Terminal 2
    python3 scripts/measure.py --tag optimized --match "component_container_mt"

The script samples RSS (kB) and CPU time (user+sys, seconds) of every
process whose name matches --match every --interval seconds, sums them,
and writes:
    results_<tag>.csv        (per-sample totals)
    summary_<tag>.txt        (mean / max RSS, mean CPU rate, runtime)

Press Ctrl-C to stop sampling; the summary is printed and saved.
"""

import argparse
import csv
import os
import signal
import statistics
import subprocess
import sys
import time


def list_matching_pids(match_regex: str):
    """Return list of (pid, name) for processes whose name matches the regex."""
    try:
        out = subprocess.check_output(
            ["ps", "-eo", "pid=,comm="], text=True
        ).splitlines()
    except subprocess.CalledProcessError:
        return []
    import re
    rx = re.compile(match_regex)
    res = []
    for line in out:
        line = line.strip()
        if not line:
            continue
        parts = line.split(None, 1)
        if len(parts) != 2:
            continue
        pid, name = parts
        if rx.search(name):
            res.append((int(pid), name))
    return res


def read_rss_kb(pid: int):
    """Return RSS in kB from /proc/<pid>/status (VmRSS), or 0 if gone."""
    try:
        with open(f"/proc/{pid}/status") as f:
            for line in f:
                if line.startswith("VmRSS:"):
                    return int(line.split()[1])
    except (FileNotFoundError, ProcessLookupError, ValueError, PermissionError):
        return 0
    return 0


def read_cpu_seconds(pid: int):
    """Return user+sys CPU time in seconds from /proc/<pid>/stat."""
    try:
        with open(f"/proc/{pid}/stat") as f:
            fields = f.read().split()
        # fields[13]=utime ticks, fields[14]=stime ticks
        utime = int(fields[13])
        stime = int(fields[14])
        clk = os.sysconf(os.sysconf_names["SC_CLK_TCK"])
        return (utime + stime) / clk
    except (FileNotFoundError, ProcessLookupError, ValueError, PermissionError, IndexError):
        return 0.0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--tag", required=True, help="label for output files")
    ap.add_argument(
        "--match",
        required=True,
        help="regex matched against process 'comm' names (ps -eo comm)",
    )
    ap.add_argument("--interval", type=float, default=1.0)
    ap.add_argument("--outdir", default=os.path.dirname(os.path.abspath(__file__)) + "/..")
    args = ap.parse_args()

    outdir = os.path.abspath(args.outdir)
    os.makedirs(outdir, exist_ok=True)
    csv_path = os.path.join(outdir, f"results_{args.tag}.csv")
    sum_path = os.path.join(outdir, f"summary_{args.tag}.txt")

    samples = []  # (t, rss_kb_total, cpu_s_total, n_procs)
    prev_cpu = None
    prev_t = None
    running = {"on": True}

    def handle_sigint(sig, frame):
        running["on"] = False

    signal.signal(signal.SIGINT, handle_sigint)

    print(f"[measure:{args.tag}] matching /{args.match}/ every {args.interval}s")
    print(f"[measure:{args.tag}] writing {csv_path}")
    print("[measure] Ctrl-C to stop and print summary")

    start = time.time()
    while running["on"]:
        procs = list_matching_pids(args.match)
        rss_total = sum(read_rss_kb(pid) for pid, _ in procs)
        cpu_total = sum(read_cpu_seconds(pid) for pid, _ in procs)
        t = time.time() - start
        cpu_rate = 0.0
        if prev_cpu is not None and prev_t is not None:
            cpu_rate = (cpu_total - prev_cpu) / max(t - prev_t, 1e-6)
        samples.append((t, rss_total, cpu_total, len(procs), cpu_rate))
        print(
            f"  t={t:6.1f}s procs={len(procs):2d} "
            f"RSS={rss_total/1024:8.2f} MB CPU={cpu_total:7.2f}s "
            f"({cpu_rate*100:5.1f}% core)"
        )
        prev_cpu, prev_t = cpu_total, t
        # sleep in small chunks to react to Ctrl-C promptly
        slept = 0.0
        while slept < args.interval and running["on"]:
            time.sleep(min(0.2, args.interval - slept))
            slept += 0.2

    # Write CSV.
    with open(csv_path, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["t_s", "rss_kb_total", "cpu_s_total", "n_procs", "cpu_rate_pct"])
        for row in samples:
            w.writerow([f"{row[0]:.3f}", row[1], f"{row[2]:.3f}", row[3], f"{row[4]*100:.2f}"])

    # Summary (skip first warmup sample).
    body = samples[1:] if len(samples) > 1 else samples
    rss_vals = [s[1] for s in body] or [0]
    cpu_rates = [s[4] * 100 for s in body if s[4] > 0] or [0]
    runtime = samples[-1][0] if samples else 0.0
    summary = (
        f"tag: {args.tag}\n"
        f"match: {args.match}\n"
        f"runtime_s: {runtime:.2f}\n"
        f"samples: {len(samples)}\n"
        f"rss_mean_MB: {statistics.mean(rss_vals)/1024:.2f}\n"
        f"rss_max_MB:  {max(rss_vals)/1024:.2f}\n"
        f"rss_min_MB:  {min(rss_vals)/1024:.2f}\n"
        f"cpu_mean_pct_core: {statistics.mean(cpu_rates):.2f}\n"
        f"cpu_max_pct_core:  {max(cpu_rates):.2f}\n"
        f"total_cpu_s: {samples[-1][2] if samples else 0.0:.2f}\n"
    )
    with open(sum_path, "w") as f:
        f.write(summary)
    print("\n==== SUMMARY ====")
    print(summary)
    print(f"CSV:  {csv_path}")
    print(f"TXT:  {sum_path}")


if __name__ == "__main__":
    main()
