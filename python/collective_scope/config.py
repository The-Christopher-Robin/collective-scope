"""Config loading and serialization for the csim backend.

The csim binary reads a plain ``key=value`` format to stay dependency free.
On the Python side we prefer YAML because sweeps are much easier to write,
then translate down to the flat format before handing it to csim.
"""

from __future__ import annotations

from dataclasses import dataclass, field, asdict
from pathlib import Path
from typing import Any, List, Mapping, Tuple

import yaml


@dataclass
class HostKnobs:
    numa_pin: int = 1
    cpu_affinity: int = 1
    qp_batch: int = 8
    zero_copy: int = 1


@dataclass
class DcqcnKnobs:
    kmin_bytes: float = 32 * 1024
    kmax_bytes: float = 120 * 1024
    pmax: float = 0.01
    alpha_init: float = 0.5
    g: float = 1.0 / 256.0
    rate_ai_gbps: float = 5.0
    pfc_threshold_bytes: float = 200 * 1024
    pfc_resume_bytes: float = 80 * 1024


@dataclass
class SimConfig:
    num_ranks: int = 8
    link_bandwidth_gbps: float = 100.0
    link_base_latency_us: float = 2.0
    link_queue_depth_bytes: float = 1 * 1024 * 1024

    message_bytes: int = 64 * 1024 * 1024
    chunk_bytes: int = 4 * 1024

    op: str = "allreduce"      # allreduce | allgather | reducescatter
    algo: str = "ring"         # ring | tree
    num_iterations: int = 20

    host: HostKnobs = field(default_factory=HostKnobs)
    dcqcn: DcqcnKnobs = field(default_factory=DcqcnKnobs)

    slow_links: List[Tuple[int, int, float]] = field(default_factory=list)
    stragglers: List[Tuple[int, float]] = field(default_factory=list)
    incast_phase: bool = False

    trace_sample_every_us: int = 0
    seed: int = 42

    name: str = "baseline"
    tags: Mapping[str, str] = field(default_factory=dict)

    def to_kv(self) -> str:
        """Flatten to the key=value format the csim binary consumes."""
        lines = [
            f"num_ranks={self.num_ranks}",
            f"link_bandwidth_gbps={self.link_bandwidth_gbps}",
            f"link_base_latency_us={self.link_base_latency_us}",
            f"link_queue_depth_bytes={self.link_queue_depth_bytes}",
            f"message_bytes={self.message_bytes}",
            f"chunk_bytes={self.chunk_bytes}",
            f"op={self.op}",
            f"algo={self.algo}",
            f"num_iterations={self.num_iterations}",
            f"host.numa_pin={self.host.numa_pin}",
            f"host.cpu_affinity={self.host.cpu_affinity}",
            f"host.qp_batch={self.host.qp_batch}",
            f"host.zero_copy={self.host.zero_copy}",
            f"dcqcn.kmin_bytes={self.dcqcn.kmin_bytes}",
            f"dcqcn.kmax_bytes={self.dcqcn.kmax_bytes}",
            f"dcqcn.pmax={self.dcqcn.pmax}",
            f"dcqcn.alpha_init={self.dcqcn.alpha_init}",
            f"dcqcn.g={self.dcqcn.g}",
            f"dcqcn.rate_ai_gbps={self.dcqcn.rate_ai_gbps}",
            f"dcqcn.pfc_threshold_bytes={self.dcqcn.pfc_threshold_bytes}",
            f"dcqcn.pfc_resume_bytes={self.dcqcn.pfc_resume_bytes}",
            f"incast_phase={'true' if self.incast_phase else 'false'}",
            f"trace_sample_every_us={self.trace_sample_every_us}",
            f"seed={self.seed}",
        ]
        for src, dst, bw in self.slow_links:
            lines.append(f"slow_link={src},{dst},{bw}")
        for rank, delay in self.stragglers:
            lines.append(f"straggler={rank},{delay}")
        return "\n".join(lines) + "\n"

    def to_dict(self) -> dict:
        return asdict(self)


def load_config(path: str | Path) -> SimConfig:
    with open(path, "r", encoding="utf-8") as f:
        data: Any = yaml.safe_load(f)
    if not isinstance(data, dict):
        raise ValueError(f"config root must be a mapping, got {type(data).__name__}")

    host = HostKnobs(**(data.pop("host", {}) or {}))
    dcqcn = DcqcnKnobs(**(data.pop("dcqcn", {}) or {}))

    slow_raw = data.pop("slow_links", []) or []
    slow: List[Tuple[int, int, float]] = []
    for entry in slow_raw:
        if isinstance(entry, dict):
            slow.append((int(entry["src"]), int(entry["dst"]), float(entry["bandwidth_gbps"])))
        else:
            slow.append((int(entry[0]), int(entry[1]), float(entry[2])))

    strag_raw = data.pop("stragglers", []) or []
    strag: List[Tuple[int, float]] = []
    for entry in strag_raw:
        if isinstance(entry, dict):
            strag.append((int(entry["rank"]), float(entry["delay_us"])))
        else:
            strag.append((int(entry[0]), float(entry[1])))

    tags = data.pop("tags", {}) or {}

    return SimConfig(
        host=host,
        dcqcn=dcqcn,
        slow_links=slow,
        stragglers=strag,
        tags=tags,
        **data,
    )


def save_kv(config: SimConfig, path: str | Path) -> None:
    Path(path).write_text(config.to_kv(), encoding="utf-8")
