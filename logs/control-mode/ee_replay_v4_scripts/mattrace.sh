#!/bin/bash
# mattrace.sh: the runaway game alone with MTG_PB_LAZY_MAT_TRACE=1 (print-only diagnostic), cap 6 GB.
set -u
W=/workspaces/MagicDeckTester/.claude/worktrees/control-mode
T=/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_v4/memtest
FROZEN=/workspaces/MagicDeckTester/build/frozen/control-mode/1097c7d98be3
D=$T/mattrace
mkdir -p $D
export MTG_HEURISTIC_DEFAULTS_FILE=$FROZEN/src/ai/data/heuristic_defaults.env
export MTG_RSS_CAP_GB=6
export MTG_PB_LAZY_MAT_TRACE=1
env -C $W $FROZEN/mtg --batch $T/single_merfolkturns_5e0e63_gi16.json --cards-json $FROZEN/cards.json --threads 1 --game-log-dir $D > $D/batch.out 2> $D/batch.err
echo "rc $?" > $D/DONE
