#!/bin/bash
# revwave-restore build: focused gate (L-only and both), BloodSun 1541874 leak trace, allowance-size probe on the lost games.
set -u
B=$1; T=$2
W=/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-leak
S=/workspaces/MagicDeckTester/build/scratch/mana-proto-a
L="bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 12 --"
R="python3 $W/logs/mana-proto-a/allowance/run-allowance-focused.py"
F="python3 $W/logs/mana-proto-a/leak/focus_arms.py"
AF_ARMS=allow AF_EXTRA="MTG_AUG_ALLOWANCE_PCT=50 MTG_AUG_SPLIT_PLAYOUT=0" $L $R $T-lonly $B
$L $F $B $S/leak/bs1874-lt-$T/b p50 publoss__BloodSun_1541874 -e MTG_AUG_LEAK_TRACE=1 -e MTG_AUG_SPLIT_PLAYOUT=0
$L $F $B $S/leak/pct-$T p100,p200,p1000 gain__Elves_1542447 gain__NivMizzetCombo_1542367 gain__BloodSun_1542373 publoss__BloodSun_1541874 -e MTG_AUG_SPLIT_PLAYOUT=0
AF_ARMS=allow AF_EXTRA="MTG_AUG_ALLOWANCE_PCT=50" $L $R $T-both $B
echo RV CHAIN DONE
