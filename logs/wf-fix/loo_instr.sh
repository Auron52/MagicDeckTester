#!/usr/bin/env bash
# loo_instr.sh <outdir> <bin> <shape-json-dir> -- concurrent single-thread perf stat (instructions:u) of the leave-one-out
# arms on one 25-game chunk (deterministic at --threads 1), plus a dwarf call-graph record of the 'on' arm on the
# chunks named in PROF (deck shapes). Run under flock build/scratch/claude_box.lock. DONE marker.
set -u
out=$1; bin=$2
mkdir -p "$out"
cd /workspaces/MagicDeckTester/.claude/worktrees/wf-fix
pids=()
for j in "$out"/*.json; do
  a=$(basename "$j" .json)
  MTG_PGO=0 MTG_RSS_CAP_GB=4 MTG_BATCH_HEARTBEAT=0 MTG_SLOW_GAME_MS=0 \
    perf stat -x, -e instructions:u -o "$out/$a.stat" "$bin" --batch "$j" --threads 1 > "$out/$a.out" 2> "$out/$a.err" &
  pids+=($!)
done
for p in "${pids[@]}"; do wait "$p"; done
echo done > "$out/DONE"
