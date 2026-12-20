#!/bin/bash
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-payfix
for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
source /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s-later-inner10/env.sh
export MTG_RSS_CAP_GB=10
perf record -F 499 --call-graph dwarf,16384 -o /workspaces/MagicDeckTester/build/scratch/mana-proto-a/perf-s10/AA_A.cg.perf.data /workspaces/MagicDeckTester/build/scratch/mana-proto-a/perf-s10/mtg.profile --batch /workspaces/MagicDeckTester/build/scratch/mana-proto-a/perf-s10/AccomplishedAlchemist_A.json --threads 1 > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/perf-s10/AA_A.cg.out 2> /workspaces/MagicDeckTester/build/scratch/mana-proto-a/perf-s10/AA_A.cg.err
echo done > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/perf-s10/cg.DONE
