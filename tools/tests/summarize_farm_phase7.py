"""Join stable-scene markers to whole-frame samples; do not use GBV or HWND captures as timings."""
import argparse
import csv
import datetime
import math
import re
import statistics
from pathlib import Path


def windows(take):
    active = {}
    for line in (take / "route.log").read_text(encoding="utf-8-sig").splitlines():
        match = re.fullmatch(r"(\S+) SAMPLE-(BEGIN|END) ([a-z0-9-]+)", line)
        if not match:
            continue
        stamp, event, tag = match.groups()
        ms = datetime.datetime.fromisoformat(stamp.replace("Z", "+00:00")).timestamp() * 1000
        if event == "BEGIN":
            active[tag] = ms
        else:
            yield tag, active.pop(tag), ms
    if active:
        raise ValueError(f"Unclosed measurement windows: {active}")


def summarize(take):
    if not take.name.endswith("-field-perf") or not (take / "run/full-memory.csv").is_file():
        raise ValueError("Expected a completed instrumentation-only run, not a GBV run")
    with (take / "run/full-frame.csv").open() as stream:
        frames = list(csv.DictReader(stream))
    with (take / "run/full-memory.csv").open() as stream:
        memory = list(csv.DictReader(stream))
    for tag, start, end in windows(take):
        selected = [f for f in frames if start <= int(f["utc_ms"]) < end]
        mem = [m for m in memory if start <= int(m["utc_ms"]) < end]
        if len(selected) < 60 or not mem:
            raise ValueError(f"{tag}: insufficient samples")
        def values(key):
            return [float(f[key]) for f in selected]
        ft = sorted(values("frame_us"))
        cpu = [float(f["update_us"]) + float(f["cpu_record_us"]) for f in selected]
        row = dict(scene=tag, frames=len(ft), cpu_update_record_ms=round(statistics.median(cpu)/1000, 3),
                   gpu_ms=round(statistics.median(values("gpu_us"))/1000, 3))
        for p in (50, 95, 99):
            row[f"frame_p{p}_ms"] = round(ft[math.ceil(p/100*len(ft))-1]/1000, 3)
        row["srv_min"], row["srv_max"] = int(min(values("srv"))), int(max(values("srv")))
        for key in ("local_usage_bytes", "working_bytes", "private_bytes"):
            row[key + "_median"] = int(statistics.median(int(m[key]) for m in mem))
        yield row


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("takes", nargs="+", type=Path)
    parser.add_argument("--csv", type=Path, required=True)
    args = parser.parse_args()
    rows = [r for take in args.takes for r in summarize(take)]
    if not rows:
        raise SystemExit("No samples")
    with args.csv.open("w", encoding="utf-8", newline="") as output:
        writer = csv.DictWriter(output, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
