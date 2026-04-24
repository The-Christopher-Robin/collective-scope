from pathlib import Path

from collective_scope.analysis import summarize
from collective_scope.patterns import detect_patterns
from collective_scope.runner import TraceEvent, parse_trace

SAMPLE = Path(__file__).resolve().parents[1] / "examples" / "trace_sample.jsonl"


def _synthetic_incast(num_senders: int = 6, root: int = 0):
    evs = [TraceEvent(ev="header", t_us=None, payload={
        "ev": "header", "num_ranks": num_senders + 1, "iterations": 1,
        "algo": "ring", "op": "allreduce", "bandwidth_gbps": 100.0,
        "message_bytes": 1024,
    })]
    for src in range(1, num_senders + 1):
        for i in range(5):
            evs.append(TraceEvent(ev="ecn_mark", t_us=float(i),
                                  payload={"ev": "ecn_mark", "t_us": float(i),
                                           "src": src, "dst": root,
                                           "queue_bytes": 200000.0}))
    evs.append(TraceEvent(ev="collective_complete", t_us=100.0,
                          payload={"ev": "collective_complete",
                                   "t_us": 100.0, "iter": 0,
                                   "latency_us": 100.0}))
    evs.append(TraceEvent(ev="final", t_us=None,
                          payload={"ev": "final", "bus_bw_gbps": 50.0,
                                   "iterations": 1}))
    return evs


def test_incast_detection():
    evs = _synthetic_incast(num_senders=6, root=0)
    summary = summarize(evs)
    findings = detect_patterns(evs, summary)
    assert 0 in findings.incast_victims


def test_sample_trace_no_false_positives():
    # The short sample trace should not flag anything dramatic.
    events = parse_trace(SAMPLE)
    summary = summarize(events)
    findings = detect_patterns(events, summary)
    assert not findings.incast_victims
    # rank 1 p99 is 120us vs median ~96us (ratio 1.25); below 1.5x threshold
    assert findings.stragglers == []


def test_straggler_detection_from_rank_summaries():
    events = [
        TraceEvent(ev="header", t_us=None, payload={"ev": "header",
                    "num_ranks": 4, "iterations": 1, "algo": "ring",
                    "op": "allreduce", "bandwidth_gbps": 100.0,
                    "message_bytes": 1}),
    ]
    # rank 2 is a clear straggler
    for r, p99 in [(0, 90), (1, 95), (2, 300), (3, 92)]:
        events.append(TraceEvent(ev="rank_summary", t_us=None,
                                 payload={"ev": "rank_summary", "rank": r,
                                          "ecn_marks": 0, "pfc_pauses": 0,
                                          "p50_us": p99 * 0.9,
                                          "p95_us": float(p99),
                                          "p99_us": p99 * 1.05}))
    summary = summarize(events)
    findings = detect_patterns(events, summary)
    assert 2 in findings.stragglers
