"""CollectiveScope: RDMA/NCCL collective communication profiler."""

from .config import SimConfig, load_config, save_kv
from .runner import SimRunner, TraceEvent, parse_trace
from .analysis import CollectiveSummary, summarize
from .patterns import PatternFindings, detect_patterns

__all__ = [
    "SimConfig",
    "load_config",
    "save_kv",
    "SimRunner",
    "TraceEvent",
    "parse_trace",
    "CollectiveSummary",
    "summarize",
    "PatternFindings",
    "detect_patterns",
]

__version__ = "0.1.0"
