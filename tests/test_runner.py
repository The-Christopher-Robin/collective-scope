from pathlib import Path

import pytest

from collective_scope.runner import parse_trace, iter_trace

SAMPLE = Path(__file__).resolve().parents[1] / "examples" / "trace_sample.jsonl"


def test_parse_trace_basic():
    events = parse_trace(SAMPLE)
    assert len(events) >= 10
    kinds = {e.ev for e in events}
    assert {"header", "step_begin", "step_end", "ecn_mark", "pfc_pause",
            "collective_complete", "rank_summary", "final"}.issubset(kinds)


def test_iter_trace_streams():
    first = next(iter_trace(SAMPLE))
    assert first.ev == "header"


def test_parse_trace_rejects_garbage(tmp_path):
    bad = tmp_path / "bad.jsonl"
    bad.write_text("{not valid json}\n", encoding="utf-8")
    with pytest.raises(ValueError):
        parse_trace(bad)
