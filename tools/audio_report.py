"""Report SDL push-queue measurements. Times are not acoustic latency."""
import argparse
import csv
import json
import math
from pathlib import Path


def distribution(values):
    samples = sorted(values)
    if not samples:
        return None
    return {f"p{p}": round(samples[math.ceil(p * len(samples) / 100) - 1], 3)
            for p in (50, 95, 99, 100)}


def summarize(path, rate, target_ms):
    with path.open(newline="") as stream:
        rows = list(csv.DictReader(stream))
    pushes = [r for r in rows if int(r["produced"]) > 0]
    if len(pushes) < 2:
        raise ValueError(f"{path}: need at least two pushes")
    start = int(rows[0]["wall_ns"])

    def time(row):
        return (int(row["wall_ns"]) - start) / 1e9

    # As in the original game report, exclude the initial empty stream.
    depths = [(time(r), int(r["queue_before"]) * 1000 / rate) for r in pushes[1:]]
    gaps = [int(r["loop_gap_ns"]) / 1e6 for r in rows[1:]]
    last_bad = max((i for i, (_, d) in enumerate(depths)
                    if d < target_ms / 2 or d > 1.5 * target_ms), default=-1)
    recovery = None
    if last_bad < 0:
        recovery = 0.0
    elif last_bad + 1 < len(depths) and depths[-1][0] - depths[last_bad + 1][0] >= 1:
        recovery = round(depths[last_bad + 1][0], 4)
    first_drain = next((time(row) for prev, row in zip(rows, rows[1:])
                        if int(row["queue_before"]) < int(prev["queue_after"])), None)
    return {
        "path": str(path), "mode": pushes[0]["path"], "sample_rate": rate,
        "duration_s": round(time(rows[-1]), 3), "samples": len(depths),
        "queue_before_ms": distribution(d for _, d in depths),
        "queue_after_10s_ms": distribution(d for t, d in depths if t >= 10),
        "pump_gap_ms": distribution(gaps), "stalls_over_50_ms": sum(g > 50 for g in gaps),
        "first_drain_s": first_drain, "settled_s": recovery,
        "pipe_underruns": int(rows[-1]["pipe_underruns"]),
        "clears": sum(int(r["clear"]) for r in rows),
        "failed_writes": sum(r.get("push_ok") == "0" for r in rows),
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rate", type=int, required=True, help="input sample rate in Hz")
    parser.add_argument("--target-ms", type=float, default=60)
    parser.add_argument("files", nargs="+", type=Path)
    args = parser.parse_args()
    if args.rate <= 0 or not math.isfinite(args.target_ms) or args.target_ms <= 0:
        parser.error("rate and target must be positive")
    print(json.dumps([summarize(path, args.rate, args.target_ms) for path in args.files], indent=2))
