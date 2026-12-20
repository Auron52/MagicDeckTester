#!/bin/bash
# Native (A off) at play settings with the mana completeness oracle on; one game at a time, niced.
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-payfix
S=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/a-benefit
O=$S/oracle; mkdir -p $O
B=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/mtg.inner10
for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
source /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s-later-inner10/env.sh
export MTG_MANA_SOLVER_PLAY=0 MTG_MANA_SOLVER_AUGMENT_EXT=0 MTG_MANA_ORACLE=1
for g in "$@"; do
  deck=$(python3 -c "import json;print({x[1]:x[4] for x in json.load(open('$S/gains.json'))}[$g])")
  mkdir -p $O/$g
  nice -n 10 $B "$deck" --games 1 --seed $g --game-index $g --max-turns 8 --threads 1 --log-dir $O/$g > $O/$g.out 2>&1
  echo "$g $(grep 'avg (turns)' $O/$g.out | awk '{print $4}')" >> $O/results
done
