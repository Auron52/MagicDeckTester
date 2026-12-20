#!/bin/bash
# Native (A off) at --depth 8 --budget-ms 0 --ignore-play-profile, one game at a time, niced.
# usage: run_d8.sh <tag> <game>...   (deck looked up in gains.json)
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-payfix
S=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/a-benefit
O=$S/d8b0; mkdir -p $O
B=${BIN:-/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/mtg.inner10}
tag=$1; shift
for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
source /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s-later-inner10/env.sh
export MTG_MANA_SOLVER_PLAY=0 MTG_MANA_SOLVER_AUGMENT_EXT=0
for g in "$@"; do
  deck=$(python3 -c "import json;print({x[1]:x[4] for x in json.load(open('$S/gains.json'))}[$g])")
  mkdir -p $O/${tag}_$g
  t0=$(date +%s)
  nice -n 10 $B "$deck" --games 1 --seed $g --game-index $g --max-turns 8 --threads 1 --depth 8 --budget-ms 0 --ignore-play-profile --log-dir $O/${tag}_$g > $O/${tag}_$g.out 2>&1 &
  pid=$!; note=""; cpu=0
  while kill -0 $pid 2>/dev/null; do
    sleep 5
    c=$(ps -o times= -p $pid 2>/dev/null | tr -d " "); [ -n "$c" ] && cpu=$c
    if [ -n "$LIMIT" ] && [ "$cpu" -gt "$LIMIT" ]; then kill $pid; note="ABANDONED>${LIMIT}cpu-s"; fi
  done
  t1=$(date +%s)
  echo "$g $(grep 'avg (turns)' $O/${tag}_$g.out | awk '{print $4}') wall=$((t1-t0))s cpu=${cpu}s $note" | tee -a $O/${tag}.results
done
