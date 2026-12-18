#!/bin/bash
# Attribution runs for the split's two components (MTG_AUG_SPLIT_LISTS / MTG_AUG_SPLIT_PLAYOUT), focused set at p50.
# usage: sub_chain.sh <binary>   (each run through box_lane, 2 slots; serial)
set -eu
B=$1
W=/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-leak
L="bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 12 --"
R="python3 $W/logs/mana-proto-a/allowance/run-allowance-focused.py"
AF_ARMS=allow AF_EXTRA="MTG_AUG_ALLOWANCE_PCT=50" $L $R sub-both $B
AF_EXTRA="MTG_AUG_ALLOWANCE_PCT=50 MTG_AUG_SPLIT_PLAYOUT=0" $L $R sub-lonly $B
AF_ARMS=allow AF_EXTRA="MTG_AUG_ALLOWANCE_PCT=50 MTG_AUG_SPLIT_LISTS=0" $L $R sub-ponly $B
AF_ARMS=allow AF_EXTRA="MTG_AUG_ALLOWANCE_PCT=50 MTG_AUG_SPLIT_LISTS=0 MTG_AUG_SPLIT_PLAYOUT=0" $L $R sub-none $B
echo CHAIN DONE
