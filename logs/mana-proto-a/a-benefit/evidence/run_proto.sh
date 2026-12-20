#!/bin/bash
# Prototype native (A off) + MTG_SAME_PLAN_HASTE_SEQ at play settings; one game at a time. usage: run_proto.sh <tag> <games...>
cd /workspaces/MagicDeckTester/.claude/worktrees/native-haste-seq
S=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/a-benefit
O=$S/proto; mkdir -p $O
B=$S/${BIN:-mtg.hasteseq}
tag=$1; shift
for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
source /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s-later-inner10/env.sh
export MTG_MANA_SOLVER_PLAY=0 MTG_MANA_SOLVER_AUGMENT_EXT=0 $EXTRA
for g in "$@"; do
  deck=$(python3 -c "import json;print({x[1]:x[4] for x in json.load(open('$S/gains.json'))}[$g])")
  mkdir -p $O/${tag}_$g; t0=$(date +%s%N)
  nice -n 10 $B "$deck" --games 1 --seed $g --game-index $g --max-turns 8 --threads 1 $ARGS --log-dir $O/${tag}_$g > $O/${tag}_$g.out 2>&1
  t1=$(date +%s%N)
  echo "$g $(grep 'avg (turns)' $O/${tag}_$g.out | awk '{print $4}') ms=$(( (t1-t0)/1000000 ))" >> $O/${tag}.results
done
