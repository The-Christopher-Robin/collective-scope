"""Prometheus metrics exporter.

Exposes per-rank and per-run gauges so Grafana can plot collective completion
time, ECN/PFC counts, and bus bandwidth next to the host fabric metrics the
operator is already scraping.
"""

from __future__ import annotations

from typing import Optional

from prometheus_client import CollectorRegistry, Gauge, start_http_server

from .analysis import CollectiveSummary
from .patterns import PatternFindings


class CollectiveMetrics:
    def __init__(self, registry: Optional[CollectorRegistry] = None,
                 namespace: str = "collective_scope") -> None:
        self.registry = registry or CollectorRegistry()

        def g(name: str, desc: str, labels: tuple = ()) -> Gauge:
            return Gauge(f"{namespace}_{name}", desc, labelnames=labels,
                         registry=self.registry)

        self.bus_bw = g("bus_bandwidth_gbps", "All-reduce bus bandwidth (Gb/s)", ("run",))
        self.mean_iter = g("iter_latency_us_mean", "Mean collective iteration latency (us)", ("run",))
        self.p99_iter = g("iter_latency_us_p99", "p99 collective iteration latency (us)", ("run",))
        self.ecn_total = g("ecn_marks_total", "Total ECN marks across the fabric", ("run",))
        self.pfc_total = g("pfc_pauses_total", "Total PFC pauses issued", ("run",))

        self.rank_p99 = g("rank_step_latency_us_p99", "Per-rank step p99 latency (us)", ("run", "rank"))
        self.rank_ecn = g("rank_ecn_marks", "Per-rank ECN marks", ("run", "rank"))
        self.rank_pfc = g("rank_pfc_pauses", "Per-rank PFC pauses received", ("run", "rank"))

        self.incast_victim = g("incast_victim", "1 if rank flagged as incast victim", ("run", "rank"))
        self.straggler = g("straggler", "1 if rank flagged as straggler", ("run", "rank"))

    def publish(self, run: str, summary: CollectiveSummary,
                findings: Optional[PatternFindings] = None) -> None:
        self.bus_bw.labels(run=run).set(summary.bus_bandwidth_gbps)
        self.mean_iter.labels(run=run).set(summary.mean_iter_us)
        self.p99_iter.labels(run=run).set(summary.p99_iter_us)
        self.ecn_total.labels(run=run).set(summary.total_ecn_marks)
        self.pfc_total.labels(run=run).set(summary.total_pfc_pauses)

        for rank, rs in summary.per_rank.items():
            self.rank_p99.labels(run=run, rank=str(rank)).set(rs.p99_us)
            self.rank_ecn.labels(run=run, rank=str(rank)).set(rs.ecn_marks)
            self.rank_pfc.labels(run=run, rank=str(rank)).set(rs.pfc_pauses)
            self.incast_victim.labels(run=run, rank=str(rank)).set(0)
            self.straggler.labels(run=run, rank=str(rank)).set(0)

        if findings:
            for r in findings.incast_victims:
                self.incast_victim.labels(run=run, rank=str(r)).set(1)
            for r in findings.stragglers:
                self.straggler.labels(run=run, rank=str(r)).set(1)


def serve(port: int = 9400, registry: Optional[CollectorRegistry] = None) -> None:
    start_http_server(port, registry=registry)
