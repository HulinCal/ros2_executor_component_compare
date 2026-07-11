#!/usr/bin/env python3
"""Compare summaries produced by measure.py and print the speedup / savings.

Usage:
    python3 scripts/compare.py

Reads summary_default.txt and summary_optimized.txt from the project root
(if present) and prints a side-by-side table with the improvement ratios.
"""

import os
import sys


def parse_summary(path):
    d = {}
    if not os.path.exists(path):
        return None
    with open(path) as f:
        for line in f:
            if ":" not in line:
                continue
            k, _, v = line.partition(":")
            d[k.strip()] = v.strip()
    return d


def to_float(d, key):
    if not d or key not in d:
        return float("nan")
    try:
        return float(d[key].split()[0])
    except (ValueError, IndexError):
        return float("nan")


def fmt_ratio(better, base, opt):
    if base == 0 or base != base or opt != opt:  # nan check
        return "n/a"
    if base == opt:
        return "1.00x (same)"
    r = base / opt
    if better == "lower":
        return f"{r:.2f}x lower" if opt < base else f"{1/r:.2f}x higher"
    else:  # higher is better (throughput)
        r = opt / base
        return f"{r:.2f}x higher" if opt > base else f"{1/r:.2f}x lower"


def main():
    root = os.path.dirname(os.path.abspath(__file__)) + "/.."
    base = parse_summary(os.path.join(root, "summary_default.txt"))
    opt = parse_summary(os.path.join(root, "summary_optimized.txt"))

    if base is None:
        print("summary_default.txt not found. Run measure.py --tag default first.")
        sys.exit(1)
    if opt is None:
        print("summary_optimized.txt not found. Run measure.py --tag optimized first.")
        sys.exit(1)

    rows = [
        ("runtime_s",          "Runtime (s)",          "lower"),
        ("rss_mean_MB",        "RSS mean (MB)",        "lower"),
        ("rss_max_MB",         "RSS max (MB)",         "lower"),
        ("cpu_mean_pct_core",  "CPU mean (% core)",    "lower"),
        ("cpu_max_pct_core",   "CPU max (% core)",     "lower"),
        ("total_cpu_s",        "Total CPU (s)",        "lower"),
    ]

    print(f"\n{'Metric':<22}{'Default':>16}{'Optimized':>16}  Improvement")
    print("-" * 70)
    for key, label, better in rows:
        b = to_float(base, key)
        o = to_float(opt, key)
        print(f"{label:<22}{b:>16.2f}{o:>16.2f}  {fmt_ratio(better, b, o)}")

    print("\nNote: latency / throughput come from the consumer node's own log")
    print("output (rate=... latency(us) mean=...). Copy those numbers into")
    print("the table manually for the full picture, or grep them with:")
    print("  ros2 launch ... 2>&1 | grep 'latency(us)' | tail -5")
    print()


if __name__ == "__main__":
    main()
