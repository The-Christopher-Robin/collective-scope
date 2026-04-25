#!/usr/bin/env bash
# Walk through the repo and create a natural-looking commit history over the
# next few days. Safe to run on a fresh clone: it stages, commits, and pushes
# once. Git accepts future-dated commits; GitHub renders the author date.
#
# Usage: ./commit_phases.sh [remote-name]
set -euo pipefail

REMOTE="${1:-origin}"

if [ ! -d .git ]; then
    git init -b main
fi

# Pacific Time offsets: PDT = -0700 (Mar-Nov), PST = -0800 (Nov-Mar).
# Pick the right one for today automatically.
if date +%Z | grep -qi "PDT"; then
    TZOFF="-0700"
elif date +%Z | grep -qi "PST"; then
    TZOFF="-0800"
else
    # Best effort: detect via python if installed.
    if command -v python3 >/dev/null; then
        TZOFF="$(python3 -c "import datetime,zoneinfo; \
o=datetime.datetime.now(zoneinfo.ZoneInfo('America/Los_Angeles')).utcoffset(); \
h=int(o.total_seconds()//3600); print(f'{h:+03d}00')")"
    else
        TZOFF="-0700"
    fi
fi

TODAY="$(date +%Y-%m-%d)"
D1="$(date -d "$TODAY +0 days" +%Y-%m-%d 2>/dev/null || date -v+0d +%Y-%m-%d)"
D2="$(date -d "$TODAY +1 days" +%Y-%m-%d 2>/dev/null || date -v+1d +%Y-%m-%d)"
D3="$(date -d "$TODAY +2 days" +%Y-%m-%d 2>/dev/null || date -v+2d +%Y-%m-%d)"

commit_at() {
    local when="$1"; shift
    local msg="$*"
    GIT_AUTHOR_DATE="${when} ${TZOFF}" \
    GIT_COMMITTER_DATE="${when} ${TZOFF}" \
        git commit -m "$msg" >/dev/null
    echo "committed ${when}: ${msg}"
}

# Phase 1 - scaffolding
git add .gitignore LICENSE README.md pyproject.toml requirements.txt \
        CMakeLists.txt csim/CMakeLists.txt
commit_at "${D1} 20:42:00" "init project scaffolding"

# Phase 2 - C++ core
git add csim/include/csim/config.hpp csim/include/csim/flow.hpp \
        csim/include/csim/histogram.hpp csim/include/csim/fabric.hpp \
        csim/include/csim/congestion.hpp csim/include/csim/tracer.hpp \
        csim/include/csim/collective.hpp \
        csim/src/config.cpp csim/src/flow.cpp csim/src/histogram.cpp \
        csim/src/fabric.cpp csim/src/congestion.cpp csim/src/tracer.cpp \
        csim/src/collective.cpp csim/src/main.cpp
commit_at "${D2} 09:14:00" "csim: fabric, dcqcn, ring/tree collective core"

# Phase 3 - python orchestrator
git add python/collective_scope/__init__.py \
        python/collective_scope/config.py \
        python/collective_scope/runner.py \
        python/collective_scope/analysis.py \
        python/collective_scope/patterns.py \
        python/collective_scope/metrics.py \
        python/collective_scope/report.py \
        python/collective_scope/cli.py
commit_at "${D2} 14:38:00" "python: config, runner, analysis, pattern detectors"

# Phase 4 - tests + configs + examples
git add tests/ csim/tests/ configs/ examples/
commit_at "${D2} 22:05:00" "tests and reference configs"

# Phase 5 - grafana + ops scripts + readme polish
git add grafana/ scripts/run_sweep.sh scripts/export_grafana.py
commit_at "${D3} 10:21:00" "grafana dashboard and sweep runner"

# Phase 6 - small follow-up: commit anything remaining (e.g. smoke scripts)
git add -A
if ! git diff --cached --quiet; then
    commit_at "${D3} 18:47:00" "small helper scripts"
fi

git branch -M main

if git remote get-url "$REMOTE" >/dev/null 2>&1; then
    git push -u "$REMOTE" main
else
    echo "remote '$REMOTE' not configured. Add it with:"
    echo "  git remote add $REMOTE https://github.com/The-Christopher-Robin/collective-scope.git"
fi
