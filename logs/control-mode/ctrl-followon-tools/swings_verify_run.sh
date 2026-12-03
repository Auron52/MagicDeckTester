#!/bin/bash
# swings verification on the frozen v4 binary: run.sh <swings>  (1 thread; [ctrl-inject] attack lines in batch.err)
set -u
N=$1
D=/workspaces/MagicDeckTester/build/scratch/ctrl-followon/swings_verify
W=/workspaces/MagicDeckTester/.claude/worktrees/control-mode
FROZEN=/workspaces/MagicDeckTester/build/frozen/control-mode/1097c7d98be3
export MTG_HEURISTIC_DEFAULTS_FILE=$FROZEN/src/ai/data/heuristic_defaults.env
export MTG_CTRL_CLOCK_SWINGS=$N
export MTG_BATCH_HEARTBEAT=0
mkdir -p $D/s$N
env -C $W $FROZEN/mtg --batch $D/m.json --cards-json $FROZEN/cards.json --threads 1 --game-log-dir $D/s$N > $D/s$N/batch.out 2> $D/s$N/batch.err
echo $? > $D/s$N/DONE
