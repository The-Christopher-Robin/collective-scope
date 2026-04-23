"""Invoke the csim binary and parse JSONL traces."""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Iterable, Iterator, List, Optional

from .config import SimConfig


@dataclass
class TraceEvent:
    ev: str
    t_us: Optional[float]
    payload: dict

    @classmethod
    def from_json(cls, obj: dict) -> "TraceEvent":
        return cls(ev=obj.get("ev", "unknown"), t_us=obj.get("t_us"), payload=obj)


def parse_trace(path: str | Path) -> List[TraceEvent]:
    """Parse a JSONL trace file into ``TraceEvent`` records."""
    events: List[TraceEvent] = []
    with open(path, "r", encoding="utf-8") as f:
        for lineno, line in enumerate(f, 1):
            line = line.strip()
            if not line:
                continue
            try:
                obj = json.loads(line)
            except json.JSONDecodeError as e:
                raise ValueError(f"bad trace line {lineno}: {e}") from e
            events.append(TraceEvent.from_json(obj))
    return events


def iter_trace(path: str | Path) -> Iterator[TraceEvent]:
    """Stream a trace one event at a time. Preferred for huge runs."""
    with open(path, "r", encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            yield TraceEvent.from_json(json.loads(line))


def _find_default_binary() -> Optional[str]:
    env_override = os.environ.get("CSIM_BIN")
    if env_override and Path(env_override).exists():
        return env_override
    # usual build locations relative to repo root
    here = Path(__file__).resolve().parents[2]
    for candidate in [
        here / "build" / "csim" / "csim",
        here / "build" / "csim" / "csim.exe",
        here / "build" / "Release" / "csim.exe",
        here / "build" / "csim" / "Release" / "csim.exe",
    ]:
        if candidate.exists():
            return str(candidate)
    # then PATH
    path_hit = shutil.which("csim")
    return path_hit


class SimRunner:
    """Thin wrapper around the csim binary."""

    def __init__(self, binary: Optional[str] = None) -> None:
        chosen = binary or _find_default_binary()
        if chosen is None:
            raise FileNotFoundError(
                "csim binary not found. Build the project (cmake --build) or set CSIM_BIN."
            )
        self.binary = chosen

    def run(
        self,
        config: SimConfig,
        out_path: Optional[str | Path] = None,
        timeout_sec: float = 300.0,
    ) -> Path:
        if out_path is None:
            fd, tmp = tempfile.mkstemp(prefix="csim_trace_", suffix=".jsonl")
            os.close(fd)
            out_path = Path(tmp)
        else:
            out_path = Path(out_path)

        proc = subprocess.run(
            [self.binary, "--out", str(out_path)],
            input=config.to_kv(),
            text=True,
            capture_output=True,
            timeout=timeout_sec,
        )
        if proc.returncode != 0:
            raise RuntimeError(
                f"csim exited with {proc.returncode}:\nSTDERR:\n{proc.stderr}"
            )
        return out_path

    def run_and_parse(
        self,
        config: SimConfig,
        out_path: Optional[str | Path] = None,
    ) -> List[TraceEvent]:
        trace = self.run(config, out_path=out_path)
        return parse_trace(trace)
