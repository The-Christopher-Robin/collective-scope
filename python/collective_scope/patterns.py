"""Pattern detectors for incast, slow-link, and straggler signatures.

These are deliberately simple heuristics. They run on the summarized trace and
tag runs for follow-up attention. They do not try to be a full anomaly
detector; the goal is to flag obvious fabric pathologies in sweep output.
"""

from __future__ import annotations

from dataclasses import dataclass, field
from typing import Dict, List, Tuple

import numpy as np

from .analysis import CollectiveSummary
from .runner import TraceEvent


INCAST_ECN_RATIO = 0.35
INCAST_MIN_ECN = 8              # too noisy to fire on a handful of marks
INCAST_MIN_SOURCES = 3          # rule out ring-neighbor dominance
SLOW_LINK_QUEUE_FLOOR = 48 * 1024.0    # bytes
STRAGGLER_P95_MULT = 1.5


@dataclass
class PatternFindings:
    incast_victims: List[int] = field(default_factory=list)
    slow_links: List[Tuple[int, int]] = field(default_factory=list)
    stragglers: List[int] = field(default_factory=list)
    notes: List[str] = field(default_factory=list)

    def any(self) -> bool:
        return bool(self.incast_victims or self.slow_links or self.stragglers)


def _link_ecn_counts(events: List[TraceEvent]) -> Dict[Tuple[int, int], int]:
    counts: Dict[Tuple[int, int], int] = {}
    for ev in events:
        if ev.ev != "ecn_mark":
            continue
        key = (int(ev.payload["src"]), int(ev.payload["dst"]))
        counts[key] = counts.get(key, 0) + 1
    return counts


def _link_queue_peaks(events: List[TraceEvent]) -> Dict[Tuple[int, int], float]:
    peaks: Dict[Tuple[int, int], float] = {}
    for ev in events:
        if ev.ev not in ("ecn_mark", "pfc_pause"):
            continue
        key = (int(ev.payload["src"]), int(ev.payload["dst"]))
        q = float(ev.payload.get("queue_bytes", 0.0))
        if q > peaks.get(key, 0.0):
            peaks[key] = q
    return peaks


def detect_patterns(events: List[TraceEvent],
                    summary: CollectiveSummary) -> PatternFindings:
    findings = PatternFindings()

    ecn_counts = _link_ecn_counts(events)

    # --- Incast: a destination drawing marks from multiple distinct sources
    dst_totals: Dict[int, int] = {}
    dst_sources: Dict[int, set] = {}
    for (src, dst), c in ecn_counts.items():
        dst_totals[dst] = dst_totals.get(dst, 0) + c
        dst_sources.setdefault(dst, set()).add(src)
    total = sum(dst_totals.values())
    if total >= INCAST_MIN_ECN:
        for dst, c in dst_totals.items():
            share = c / total
            n_src = len(dst_sources.get(dst, set()))
            if share >= INCAST_ECN_RATIO and n_src >= INCAST_MIN_SOURCES:
                findings.incast_victims.append(dst)
                findings.notes.append(
                    f"rank {dst} absorbed {100*share:.1f}% of ECN marks "
                    f"from {n_src} distinct sources (incast)"
                )

    # --- Slow link: any link with high queue peaks AND elevated ECN share
    peaks = _link_queue_peaks(events)
    if ecn_counts:
        ecn_median = float(np.median(list(ecn_counts.values())))
        for link, c in ecn_counts.items():
            peak = peaks.get(link, 0.0)
            if peak >= SLOW_LINK_QUEUE_FLOOR and c >= 2 * max(1.0, ecn_median):
                findings.slow_links.append(link)
                findings.notes.append(
                    f"link {link[0]}->{link[1]} ecn={c} peak_queue={peak:.0f}B"
                )

    # --- Straggler: rank with p95 >> peer median p95
    if summary.per_rank:
        p95s = np.array([r.p95_us for r in summary.per_rank.values()])
        if len(p95s) > 1 and np.median(p95s) > 0:
            threshold = float(np.median(p95s)) * STRAGGLER_P95_MULT
            for rank, rs in summary.per_rank.items():
                if rs.p95_us >= threshold:
                    findings.stragglers.append(rank)
                    findings.notes.append(
                        f"rank {rank} p95={rs.p95_us:.1f}us vs median {np.median(p95s):.1f}us"
                    )

    return findings
