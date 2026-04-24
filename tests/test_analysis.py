from pathlib import Path

from collective_scope.analysis import summarize
from collective_scope.runner import parse_trace

SAMPLE = Path(__file__).resolve().parents[1] / "examples" / "trace_sample.jsonl"


def test_summarize_sample_trace():
    events = parse_trace(SAMPLE)
    s = summarize(events)

    assert s.num_ranks == 4
    assert s.iterations == 3
    assert s.algo == "ring"
    assert s.bus_bandwidth_gbps == 92.5
    assert s.total_ecn_marks == 1
    assert s.total_pfc_pauses == 1

    assert len(s.iter_latency_us) == 3
    assert abs(s.mean_iter_us - (540.1 + 545.3 + 551.4) / 3) < 1e-6

    # per-rank rollup should have all 4 ranks
    assert set(s.per_rank.keys()) == {0, 1, 2, 3}
    assert s.per_rank[1].pfc_pauses == 1
    assert s.per_rank[1].p99_us == 120.0


def test_as_row_has_expected_fields():
    events = parse_trace(SAMPLE)
    row = summarize(events).as_row()
    for key in ("num_ranks", "algo", "op", "bus_bw_gbps", "p99_iter_us",
                "ecn_marks", "pfc_pauses"):
        assert key in row
