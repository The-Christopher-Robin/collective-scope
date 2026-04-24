#!/usr/bin/env bash
# Runs the DCQCN sweep and the two reference configs, then prints a summary.
#
# Expects the csim binary to already be built (see README).
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$REPO_ROOT"

if [ -z "${CSIM_BIN:-}" ]; then
    for cand in build/csim/csim build/csim/csim.exe \
                build/Release/csim.exe build/csim/Release/csim.exe; do
        if [ -x "$cand" ]; then
            export CSIM_BIN="$REPO_ROOT/$cand"
            break
        fi
    done
fi

if [ -z "${CSIM_BIN:-}" ]; then
    echo "csim binary not found. Build it first:"
    echo "  cmake -S . -B build && cmake --build build -j"
    exit 1
fi

OUT=runs/sweep_$(date +%Y%m%d_%H%M%S)
mkdir -p "$OUT"

collective-scope run configs/baseline_8rank.yaml \
    --binary "$CSIM_BIN" \
    --out "$OUT/baseline.jsonl" \
    --report "$OUT"

collective-scope sweep configs/dcqcn_sweep.yaml \
    --binary "$CSIM_BIN" \
    --sweep-on dcqcn.rate_ai_gbps \
    --values 1.0 2.5 5.0 8.0 12.0 \
    --out-dir "$OUT/sweep"

collective-scope run configs/llm_1p3b_allreduce.yaml \
    --binary "$CSIM_BIN" \
    --out "$OUT/llm.jsonl" \
    --report "$OUT"

echo
echo "Done. Outputs in $OUT"
ls -la "$OUT"
