#!/bin/bash
# usage: run.sh <deck>   -- perf A then O, 1 thread each, Profile build of 59f53dff
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-payfix
for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
source /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s-later-inner10/env.sh
export MTG_RSS_CAP_GB=10
B=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/perf-s10/mtg.profile
for t in A O; do
  perf record -F 999 -o /workspaces/MagicDeckTester/build/scratch/mana-proto-a/perf-s10/$1_$t.perf.data $B --batch /workspaces/MagicDeckTester/build/scratch/mana-proto-a/perf-s10/$1_$t.json --threads 1 > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/perf-s10/$1_$t.out 2> /workspaces/MagicDeckTester/build/scratch/mana-proto-a/perf-s10/$1_$t.err
done
echo done > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/perf-s10/$1.DONE
