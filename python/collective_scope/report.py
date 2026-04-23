"""Emit CSV and JSON reports from a sweep."""

from __future__ import annotations

import csv
import json
from pathlib import Path
from typing import Iterable, List, Mapping


def write_summary_csv(rows: Iterable[Mapping], path: str | Path) -> None:
    rows = list(rows)
    if not rows:
        Path(path).write_text("", encoding="utf-8")
        return

    fields: List[str] = []
    for r in rows:
        for k in r.keys():
            if k not in fields:
                fields.append(k)

    with open(path, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=fields)
        w.writeheader()
        for r in rows:
            w.writerow(r)


def write_summary_json(rows: Iterable[Mapping], path: str | Path) -> None:
    with open(path, "w", encoding="utf-8") as f:
        json.dump(list(rows), f, indent=2)


def render_latency_plot(iter_latencies: List[float], path: str | Path,
                         title: str = "iteration latency") -> None:
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    fig, ax = plt.subplots(figsize=(6, 3))
    ax.plot(range(len(iter_latencies)), iter_latencies, marker="o", linewidth=1.2)
    ax.set_xlabel("iteration")
    ax.set_ylabel("latency (us)")
    ax.set_title(title)
    ax.grid(True, alpha=0.3)
    fig.tight_layout()
    fig.savefig(path, dpi=120)
    plt.close(fig)
