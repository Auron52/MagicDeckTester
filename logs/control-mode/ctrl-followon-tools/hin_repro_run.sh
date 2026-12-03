#!/bin/bash
# One lane job: the frozen v4 binary on manifest m<i>.json, 1 thread, per-decision census.
# usage: run.sh <i>
set -u
I=$1
D=/workspaces/MagicDeckTester/build/scratch/ctrl-followon/hin_repro
W=/workspaces/MagicDeckTester/.claude/worktrees/control-mode
FROZEN=/workspaces/MagicDeckTester/build/frozen/control-mode/1097c7d98be3
export MTG_HEURISTIC_DEFAULTS_FILE=$FROZEN/src/ai/data/heuristic_defaults.env
export MTG_TURN_CENSUS=$D/census$I.tsv
export MTG_BATCH_HEARTBEAT=0
mkdir -p $D/out$I
env -C $W $FROZEN/mtg --batch $D/m$I.json --cards-json $FROZEN/cards.json --threads 1 --game-log-dir $D/out$I > $D/out$I/batch.out 2> $D/out$I/batch.err
echo $? > $D/out$I/DONE
