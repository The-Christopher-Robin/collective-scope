#!/usr/bin/env python3
"""Load every trace in runs/ and keep a Prometheus endpoint up for Grafana.

This is meant to be launched on the same host as the local Prometheus
instance, which should be configured to scrape :9400 on a short interval
(see grafana/dashboard.json for the matching panels).
"""

import argparse
import sys
import time
from pathlib import Path

from collective_scope.analysis import summarize
from collective_scope.metrics import CollectiveMetrics, serve
from collective_scope.patterns import detect_patterns
from collective_scope.runner import parse_trace


def main(argv=None) -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("runs", help="directory with *.jsonl trace files")
    p.add_argument("--port", type=int, default=9400)
    args = p.parse_args(argv)

    runs_dir = Path(args.runs)
    if not runs_dir.exists():
        print(f"no such directory: {runs_dir}", file=sys.stderr)
        return 1

    metrics = CollectiveMetrics()
    serve(port=args.port)
    print(f"serving metrics on :{args.port} from {runs_dir}")

    for trace in sorted(runs_dir.glob("*.jsonl")):
        events = parse_trace(trace)
        summary = summarize(events)
        findings = detect_patterns(events, summary)
        metrics.publish(run=trace.stem, summary=summary, findings=findings)
        print(f"  loaded {trace.name}: bus_bw={summary.bus_bandwidth_gbps:.1f}"
              f" Gbps, p99_iter={summary.p99_iter_us:.1f}us")

    while True:
        time.sleep(3600)


if __name__ == "__main__":
    sys.exit(main())
