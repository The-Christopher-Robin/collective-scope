from pathlib import Path

import pytest

from collective_scope.config import SimConfig, load_config, save_kv

CONFIGS = Path(__file__).resolve().parents[1] / "configs"


def test_default_sim_config_round_trip(tmp_path):
    cfg = SimConfig()
    out = tmp_path / "cfg.kv"
    save_kv(cfg, out)

    text = out.read_text(encoding="utf-8")
    assert "num_ranks=8" in text
    assert "link_bandwidth_gbps=100.0" in text
    assert "op=allreduce" in text
    assert "algo=ring" in text
    # defaults should not emit any slow_link/straggler lines
    assert "slow_link=" not in text
    assert "straggler=" not in text


def test_load_baseline_yaml():
    cfg = load_config(CONFIGS / "baseline_8rank.yaml")
    assert cfg.num_ranks == 8
    assert cfg.op == "allreduce"
    assert cfg.algo == "ring"
    assert cfg.host.qp_batch == 8
    assert cfg.dcqcn.pfc_threshold_bytes == 204800
    assert cfg.name == "baseline_8rank"


def test_load_sweep_yaml_expresses_slow_link():
    cfg = load_config(CONFIGS / "dcqcn_sweep.yaml")
    assert cfg.incast_phase is True
    assert cfg.slow_links == [(2, 3, 40.0)]

    kv = cfg.to_kv()
    assert "slow_link=2,3,40.0" in kv
    assert "incast_phase=true" in kv


def test_load_llm_yaml_straggler():
    cfg = load_config(CONFIGS / "llm_1p3b_allreduce.yaml")
    assert cfg.stragglers == [(3, 30.0)]
    kv = cfg.to_kv()
    assert "straggler=3,30.0" in kv


def test_invalid_key_rejected(tmp_path):
    bad = tmp_path / "bad.yaml"
    bad.write_text("num_ranks: 4\nnot_a_real_key: 9\n", encoding="utf-8")
    with pytest.raises(TypeError):
        load_config(bad)
