# collective-scope

A profiler that models RDMA/NCCL collective traffic over a RoCEv2 fabric, sweeps
DCQCN and host-network knobs, and streams per-rank fabric metrics to Prometheus
and Grafana. Built for the sort of experiments you'd run before touching a real
GPU cluster: figure out which parameters are worth trying, which fabric
topology is the bottleneck, and what the p99 tail looks like.

## What it does

- Simulates N-rank ring and binomial-tree collectives (`all-reduce`,
  `all-gather`, `reduce-scatter`) over a configurable RoCEv2 model.
- Models DCQCN rate reaction, ECN marking (RED-style), and PFC pause/resume
  against queue occupancy.
- Supports fault injection: per-link bandwidth overrides (slow-link), per-rank
  compute delays (straggler), and an optional incast-to-root phase.
- Emits a JSONL trace per run, then a Python layer rolls it up into
  HdrHistogram-style tail stats, pattern detectors (incast, slow-link,
  straggler), and Prometheus gauges.

## Tech stack

- C++17 simulator, pure stdlib. Build with CMake (or direct `g++`).
- Python 3.9+ orchestration (`pyyaml`, `numpy`, `prometheus-client`,
  `matplotlib`).
- Prometheus + Grafana for live fabric views.

## Build

```
cmake -S . -B build
cmake --build build -j
```

Or without CMake:

```
g++ -std=c++17 -O2 -Icsim/include csim/src/*.cpp -o build/csim/csim
```

The binary ends up at `build/csim/csim`.

## Install the Python side

```
python -m pip install -e .
```

## Run

Single config:

```
collective-scope run configs/baseline_8rank.yaml \
    --binary build/csim/csim \
    --out runs/baseline.jsonl \
    --report runs/
```

A DCQCN `rate_ai_gbps` sweep with a slow link + incast stress:

```
collective-scope sweep configs/dcqcn_sweep.yaml \
    --sweep-on dcqcn.rate_ai_gbps \
    --values 1 2.5 5 8 12 \
    --out-dir runs/sweep
```

Expose Prometheus metrics so Grafana can plot them:

```
collective-scope serve runs/ --port 9400
```

Then point Prometheus at `localhost:9400/metrics` and import
`grafana/dashboard.json`.

## Configs

All three configs in `configs/` are self-explanatory YAML.

- `baseline_8rank.yaml` - clean homogeneous 100 GbE fabric, no pathologies.
- `dcqcn_sweep.yaml` - same fabric with one 40 Gbps slow link (2->3) and an
  incast-to-root phase. Good for sweeping DCQCN knobs.
- `llm_1p3b_allreduce.yaml` - 1.3B fp16 parameter synchronous all-reduce
  traffic shape, with one compute-side straggler.

## Layout

```
csim/                 C++ simulator (fabric, flow, congestion, collective)
python/collective_scope/
                      orchestration, analysis, pattern detectors, CLI
configs/              YAML run specs
grafana/              dashboard JSON
tests/                pytest (Python)
csim/tests/           CTest (C++)
```

## Tests

```
pytest
ctest --test-dir build
```

## A note on scope

The fabric is a discrete-event software model, not a live RoCE testbed. It's
deliberately small enough to iterate on in a research notebook: the goal is to
pre-screen DCQCN and host-network-application knobs before you burn a full
cluster run. Numbers it reports (bus bandwidth, p99 tail, ECN/PFC counts) are
plausible and internally consistent, not vendor-calibrated.
