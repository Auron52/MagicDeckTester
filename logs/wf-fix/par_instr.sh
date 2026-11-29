#!/usr/bin/env bash
# par_instr.sh <outdir> <jobs.txt> -- concurrent single-thread `perf stat -e instructions:u` runs (deterministic at
# --threads 1). jobs.txt lines: <name> <binary> <manifest.json> [ENV=V ...]. Output <outdir>/<name>.{stat,out,err}.
# Run under flock build/scratch/claude_box.lock (it is one big run of many 1-thread processes). DONE marker.
set -u
out=$1; jobs=$2
mkdir -p "$out"
cd /workspaces/MagicDeckTester/.claude/worktrees/wf-fix
pids=()
while read -r name bin man envs; do
  [ -z "$name" ] && continue
  env MTG_PGO=0 MTG_RSS_CAP_GB=4 MTG_BATCH_HEARTBEAT=0 MTG_SLOW_GAME_MS=0 $envs \
    perf stat -x, -e instructions:u -o "$out/$name.stat" "$bin" --batch "$man" --threads 1 > "$out/$name.out" 2> "$out/$name.err" &
  pids+=($!)
done < "$jobs"
for p in "${pids[@]}"; do wait "$p"; done
echo done > "$out/DONE"
