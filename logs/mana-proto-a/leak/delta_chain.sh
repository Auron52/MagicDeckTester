#!/bin/bash
set -u
B=$1
W=/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-leak
L="bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 12 --"
R="python3 $W/logs/mana-proto-a/allowance/run-allowance-focused.py"
AF_ARMS=allow AF_EXTRA="MTG_AUG_ALLOWANCE_PCT=50 MTG_AUG_SPLIT_PLAYOUT=0" $L $R d1-lonly $B
AF_ARMS=allow AF_EXTRA="MTG_AUG_ALLOWANCE_PCT=50" $L $R d1-both $B
bash $W/logs/mana-proto-a/leak/axtrace_chain.sh $B /workspaces/MagicDeckTester/build/scratch/mana-proto-a/leak/axtrace-d1
echo DELTA CHAIN DONE
