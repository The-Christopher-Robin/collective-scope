"""Command-line entry point.

Typical flows::

    collective-scope run  configs/baseline_8rank.yaml --out runs/baseline.jsonl
    collective-scope sweep configs/dcqcn_sweep.yaml --out-dir runs/sweep
    collective-scope serve runs/ --port 9400
"""

from __future__ import annotations

import argparse
import json
import os
import sys
import time
from pathlib import Path
from typing import List, Optional

from .analysis import summarize, diff_summaries
from .config import SimConfig, load_config
from .metrics import CollectiveMetrics, serve
from .patterns import detect_patterns
from .report import render_latency_plot, write_summary_csv, write_summary_json
from .runner import SimRunner, parse_trace


def _cmd_run(args: argparse.Namespace) -> int:
    cfg = load_config(args.config)
    runner = SimRunner(binary=args.binary)
    out = Path(args.out) if args.out else Path(f"runs/{cfg.name}.jsonl")
    out.parent.mkdir(parents=True, exist_ok=True)

    trace_path = runner.run(cfg, out_path=out)
    events = parse_trace(trace_path)
    summary = summarize(events)
    findings = detect_patterns(events, summary)

    row = summary.as_row()
    row["name"] = cfg.name
    print(json.dumps(row, indent=2))
    if findings.any():
        print("patterns:", file=sys.stderr)
        for n in findings.notes:
            print(f"  - {n}", file=sys.stderr)

    if args.report:
        Path(args.report).mkdir(parents=True, exist_ok=True)
        write_summary_json([row], Path(args.report) / f"{cfg.name}.json")
        render_latency_plot(
            summary.iter_latency_us,
            Path(args.report) / f"{cfg.name}_iter.png",
            title=f"{cfg.name} iteration latency",
        )
    return 0


def _cmd_sweep(args: argparse.Namespace) -> int:
    cfg = load_config(args.config)
    if args.sweep_on != "dcqcn.rate_ai_gbps":
        raise NotImplementedError(
            "only dcqcn.rate_ai_gbps sweeps are wired in this build; "
            "extend _apply_override() to add more."
        )

    runner = SimRunner(binary=args.binary)
    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    rows = []
    baseline_summary = None
    for value in args.values:
        local = _clone_cfg(cfg)
        _apply_override(local, args.sweep_on, value)
        local.name = f"{cfg.name}_{args.sweep_on.replace('.', '_')}_{value}"
        trace = runner.run(local, out_path=out_dir / f"{local.name}.jsonl")
        events = parse_trace(trace)
        summary = summarize(events)
        findings = detect_patterns(events, summary)

        row = summary.as_row()
        row["name"] = local.name
        row["sweep_value"] = value
        if findings.any():
            row["pattern_notes"] = "; ".join(findings.notes)
        rows.append(row)
        if baseline_summary is None:
            baseline_summary = summary

    write_summary_csv(rows, out_dir / "sweep.csv")
    write_summary_json(rows, out_dir / "sweep.json")

    if baseline_summary and len(rows) > 1:
        # diff best-tuned vs baseline by bus bandwidth
        best_idx = max(range(len(rows)), key=lambda i: rows[i]["bus_bw_gbps"])
        if best_idx != 0:
            best_events = parse_trace(out_dir / f"{rows[best_idx]['name']}.jsonl")
            best = summarize(best_events)
            diff = diff_summaries(baseline_summary, best)
            print("tuned vs baseline:", json.dumps(diff, indent=2))
    return 0


def _cmd_serve(args: argparse.Namespace) -> int:
    runs = Path(args.runs)
    metrics = CollectiveMetrics()
    serve(port=args.port)
    print(f"serving metrics on :{args.port}")

    for trace in sorted(runs.glob("*.jsonl")):
        events = parse_trace(trace)
        summary = summarize(events)
        findings = detect_patterns(events, summary)
        metrics.publish(run=trace.stem, summary=summary, findings=findings)

    # Keep the HTTP server alive for Prometheus to scrape.
    while True:
        time.sleep(3600)


def _clone_cfg(cfg: SimConfig) -> SimConfig:
    from copy import deepcopy
    return deepcopy(cfg)


def _apply_override(cfg: SimConfig, key: str, value) -> None:
    if "." not in key:
        setattr(cfg, key, value)
        return
    head, tail = key.split(".", 1)
    target = getattr(cfg, head)
    setattr(target, tail, value)


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(prog="collective-scope",
                                description="RDMA/NCCL collective profiler")
    sub = p.add_subparsers(dest="cmd", required=True)

    run = sub.add_parser("run", help="Run a single config")
    run.add_argument("config")
    run.add_argument("--out", help="trace output path")
    run.add_argument("--binary", help="path to csim binary")
    run.add_argument("--report", help="directory to write CSV/JSON/plot")
    run.set_defaults(func=_cmd_run)

    sweep = sub.add_parser("sweep", help="Parameter sweep")
    sweep.add_argument("config")
    sweep.add_argument("--sweep-on", default="dcqcn.rate_ai_gbps")
    sweep.add_argument("--values", nargs="+", type=float, required=True)
    sweep.add_argument("--out-dir", default="runs/sweep")
    sweep.add_argument("--binary", help="path to csim binary")
    sweep.set_defaults(func=_cmd_sweep)

    srv = sub.add_parser("serve", help="Load runs/ and expose Prometheus metrics")
    srv.add_argument("runs")
    srv.add_argument("--port", type=int, default=9400)
    srv.set_defaults(func=_cmd_serve)

    return p


def main(argv: Optional[List[str]] = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
