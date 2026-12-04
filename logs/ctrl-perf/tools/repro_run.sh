#!/bin/bash
# One lane job: binary BIN on manifest <D>/<tag>.json, 1 thread, per-decision census.
# usage: repro_run.sh <bin> <scratch_dir> <tag> [extra env assignments...]
set -u
BIN=$1; D=$2; T=$3; shift 3
W=/workspaces/MagicDeckTester/.claude/worktrees/ctrl-perf
FROZEN=/workspaces/MagicDeckTester/build/frozen/control-mode/1097c7d98be3
export MTG_HEURISTIC_DEFAULTS_FILE=$FROZEN/src/ai/data/heuristic_defaults.env
[ -z "${NOCENSUS:-}" ] && export MTG_TURN_CENSUS=$D/$T.census.tsv
export MTG_BATCH_HEARTBEAT=0
for kv in "$@"; do export "$kv"; done
mkdir -p $D/$T.out
PERFW=""; [ -n "${PERF:-}" ] && PERFW="perf record -F 97 -o $D/$T.perf.data --"
/usr/bin/time -v env -C $W $PERFW $BIN --batch $D/$T.json --cards-json $FROZEN/cards.json --threads 1 --game-log-dir $D/$T.out --game-trace-dir $D/$T.out/trace > $D/$T.out/batch.out 2> $D/$T.out/batch.err
echo $? > $D/$T.DONE
