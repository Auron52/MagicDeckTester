#!/bin/bash
# Exec-trace (MTG_AUG_EXEC_TRACE) of the split-lost games under original / sidecar / fix8-shape / L-only, p50.
set -u
B=$1; O=$2
W=/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-leak
L="bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 12 --"
F="python3 $W/logs/mana-proto-a/leak/focus_arms.py"
G="gain__Beasts_1542528 gain__Elves_1542447 gain__BloodSun_1542373 publoss__BloodSun_1541874 gain__NivMizzetCombo_1542367"
$L $F $B $O/base original,sidecar $G -e MTG_AUG_EXEC_TRACE=1
$L $F $B $O/none p50 $G -e MTG_AUG_EXEC_TRACE=1 -e MTG_AUG_SPLIT_LISTS=0 -e MTG_AUG_SPLIT_PLAYOUT=0
$L $F $B $O/lonly p50 $G -e MTG_AUG_EXEC_TRACE=1 -e MTG_AUG_SPLIT_PLAYOUT=0
echo AX DONE
