#!/bin/bash
# One pooled lane batch: batch_run.sh <bin> <manifest> <outdir> <threads> [env assignments...]
set -u
BIN=$1; M=$2; O=$3; TH=$4; shift 4
W=/workspaces/MagicDeckTester/.claude/worktrees/ctrl-perf
FROZEN=/workspaces/MagicDeckTester/build/frozen/control-mode/1097c7d98be3
export MTG_HEURISTIC_DEFAULTS_FILE=$FROZEN/src/ai/data/heuristic_defaults.env
export MTG_BATCH_HEARTBEAT=0
for kv in "$@"; do export "$kv"; done
mkdir -p $O
/usr/bin/time -v env -C $W $BIN --batch $M --cards-json $FROZEN/cards.json --threads $TH --game-log-dir $O > $O/batch.out 2> $O/batch.err
echo $? > $O/DONE
