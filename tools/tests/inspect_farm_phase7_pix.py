"""Read our PIX 2509.25 timing takes. Export just the game's counters, not system trace data."""
import argparse
from bisect import bisect_right
import csv
import json
from math import ceil
from pathlib import Path
import re
import sqlite3
from statistics import median
import struct


def summarize(trace):
    take = trace.parent
    build = json.loads((take / "build.json").read_text(encoding="utf-8-sig"))
    route = (take / "route.log").read_text(encoding="utf-8-sig")
    launch = re.search(r"Launch pid=(\d+).* sha256=([0-9A-F]{64})", route)
    if not launch or launch[2] != build["sha256"] or "Exit 0" not in route:
        raise ValueError(f"{take}: incomplete capture or changed executable")
    if f"SAMPLE-BEGIN {trace.stem}" not in route or f"SAMPLE-END {trace.stem}" not in route:
        raise ValueError("Not a tagged steady scene")
    with sqlite3.connect(trace.resolve().as_uri() + "?mode=ro", uri=True) as db:
        queues = db.execute("""SELECT q.Id,p.Id FROM ApiCommandQueue q JOIN Processes p ON p.Id=q.ProcessId
            JOIN Strings t ON t.Id=q.TypeId JOIN Strings e ON e.Id=p.ImageNameId
            WHERE p.ProcessId=? AND t.Value='Direct' AND e.Value='Phase1Release.exe'""", (int(launch[1]),)).fetchall()
        if len(queues) != 1 or db.execute("SELECT max(LostEtwEventCount),max(LostEtwBufferCount) FROM CaptureStats").fetchone() != (0, 0):
            raise ValueError("Missing or ambiguous graphics queue, or ETW data loss")
        queue, process = queues[0]
        executions = db.execute("""SELECT SubmitTimestamp,BeginTimestamp,EndTimestamp FROM ApiQueueExecution
            WHERE ApiCommandQueueId=? ORDER BY SubmitTimestamp""", (queue,)).fetchall()
        labels = dict(db.execute("SELECT Id,Value FROM Strings"))
        draws = []
        for count, first, last, blob in db.execute("""SELECT g.Count,g.BeginTimestamp,g.EndTimestamp,g.ApiMarkers
            FROM GpuApiMarkerRange g JOIN Threads t ON t.Id=g.ThreadId WHERE t.ProcessRowId=?""", (process,)):
            if len(blob) != 16 * count:
                raise ValueError("Unsupported timing marker encoding")
            for string_id, stamp in struct.iter_unpack("<QQ", blob):
                if string_id not in labels or not first <= stamp <= last:
                    raise ValueError("Unrecognized marker layout")
                if labels[string_id] in ("DrawInstanced", "DrawIndexedInstanced"):
                    draws.append(stamp)
        draws.sort()
        calls, intervals, executions_ms = [], [], []
        # In this renderer PostDraw submits one direct list per stable frame. Exclude capture boundaries.
        for i in range(10, len(executions) - 10):
            prev, (submit, start, end) = executions[i - 1][0], executions[i]
            if not (prev < submit <= end and start <= end):
                raise ValueError("Bad submission interval")
            calls.append(bisect_right(draws, submit) - bisect_right(draws, prev))
            intervals.append((submit - prev) / 1e6)
            executions_ms.append((end - start) / 1e6)
        if len(calls) < 60 or min(calls) < 1 or not 1 < median(intervals) < 100:
            raise ValueError("Insufficient stable frames or incorrect time scale")
        intervals.sort()
        return dict(scene=trace.stem, frames=len(calls), draws_min=min(calls), draws_median=median(calls),
                    draws_max=max(calls), submit_p50_ms=round(median(intervals), 3),
                    submit_p95_ms=round(intervals[ceil(.95*len(intervals))-1], 3),
                    submit_p99_ms=round(intervals[ceil(.99*len(intervals))-1], 3),
                    direct_queue_execution_median_ms=round(median(executions_ms), 3))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("takes", type=Path, nargs="+")
    parser.add_argument("--csv", type=Path, required=True)
    args = parser.parse_args()
    rows = [summarize(f) for take in args.takes for f in sorted(take.glob("*.wpix"))]
    if not rows or len({r["scene"] for r in rows}) != len(rows):
        raise SystemExit("Missing or duplicated scene")
    with args.csv.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0])
        writer.writeheader()
        writer.writerows(rows)
