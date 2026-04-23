"""Aggregate collective traces into per-run summaries."""

from __future__ import annotations

from dataclasses import dataclass, field
from statistics import mean, median
from typing import Dict, Iterable, List, Optional

import numpy as np

from .runner import TraceEvent


@dataclass
class RankSummary:
    rank: int
    ecn_marks: int = 0
    pfc_pauses: int = 0
    p50_us: float = 0.0
    p95_us: float = 0.0
    p99_us: float = 0.0


@dataclass
class CollectiveSummary:
    num_ranks: int = 0
    iterations: int = 0
    algo: str = ""
    op: str = ""
    bandwidth_gbps: float = 0.0
    message_bytes: int = 0

    iter_latency_us: List[float] = field(default_factory=list)
    per_rank: Dict[int, RankSummary] = field(default_factory=dict)

    bus_bandwidth_gbps: float = 0.0
    total_ecn_marks: int = 0
    total_pfc_pauses: int = 0

    @property
    def p50_iter_us(self) -> float:
        return float(np.percentile(self.iter_latency_us, 50)) if self.iter_latency_us else 0.0

    @property
    def p95_iter_us(self) -> float:
        return float(np.percentile(self.iter_latency_us, 95)) if self.iter_latency_us else 0.0

    @property
    def p99_iter_us(self) -> float:
        return float(np.percentile(self.iter_latency_us, 99)) if self.iter_latency_us else 0.0

    @property
    def mean_iter_us(self) -> float:
        return float(np.mean(self.iter_latency_us)) if self.iter_latency_us else 0.0

    def as_row(self) -> dict:
        return {
            "num_ranks": self.num_ranks,
            "algo": self.algo,
            "op": self.op,
            "iterations": self.iterations,
            "message_bytes": self.message_bytes,
            "bus_bw_gbps": round(self.bus_bandwidth_gbps, 3),
            "mean_iter_us": round(self.mean_iter_us, 3),
            "p50_iter_us": round(self.p50_iter_us, 3),
            "p95_iter_us": round(self.p95_iter_us, 3),
            "p99_iter_us": round(self.p99_iter_us, 3),
            "ecn_marks": self.total_ecn_marks,
            "pfc_pauses": self.total_pfc_pauses,
        }


def summarize(events: Iterable[TraceEvent]) -> CollectiveSummary:
    out = CollectiveSummary()
    for ev in events:
        p = ev.payload
        if ev.ev == "header":
            out.num_ranks = int(p.get("num_ranks", 0))
            out.iterations = int(p.get("iterations", 0))
            out.algo = str(p.get("algo", ""))
            out.op = str(p.get("op", ""))
            out.bandwidth_gbps = float(p.get("bandwidth_gbps", 0.0))
            out.message_bytes = int(p.get("message_bytes", 0))
        elif ev.ev == "collective_complete":
            out.iter_latency_us.append(float(p.get("latency_us", 0.0)))
        elif ev.ev == "ecn_mark":
            out.total_ecn_marks += 1
        elif ev.ev == "pfc_pause":
            out.total_pfc_pauses += 1
        elif ev.ev == "rank_summary":
            r = int(p["rank"])
            out.per_rank[r] = RankSummary(
                rank=r,
                ecn_marks=int(p.get("ecn_marks", 0)),
                pfc_pauses=int(p.get("pfc_pauses", 0)),
                p50_us=float(p.get("p50_us", 0.0)),
                p95_us=float(p.get("p95_us", 0.0)),
                p99_us=float(p.get("p99_us", 0.0)),
            )
        elif ev.ev == "final":
            out.bus_bandwidth_gbps = float(p.get("bus_bw_gbps", 0.0))
    return out


def diff_summaries(baseline: CollectiveSummary, tuned: CollectiveSummary) -> dict:
    """Compare two runs on the metrics we care about for the write-up."""

    def pct(a: float, b: float) -> Optional[float]:
        if a == 0.0:
            return None
        return 100.0 * (b - a) / a

    return {
        "bus_bw_lift_pct": pct(baseline.bus_bandwidth_gbps, tuned.bus_bandwidth_gbps),
        "p99_iter_change_pct": pct(baseline.p99_iter_us, tuned.p99_iter_us),
        "mean_iter_change_pct": pct(baseline.mean_iter_us, tuned.mean_iter_us),
        "ecn_delta": tuned.total_ecn_marks - baseline.total_ecn_marks,
        "pfc_delta": tuned.total_pfc_pauses - baseline.total_pfc_pauses,
    }
