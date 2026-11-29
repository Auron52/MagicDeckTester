#!/bin/bash
# usage: batch.sh <bin> <manifest> <tag> [env...]
cd ${RUN_DIR:-/workspaces/MagicDeckTester/.claude/worktrees/ds-slow}
S=/workspaces/MagicDeckTester/build/scratch/ds-slow
b=$1; m=$2; t=$3; shift 3
env MTG_PGO=0 MTG_BATCH_HEARTBEAT=0 MTG_SLOW_GAME_MS=0 "$@" perf stat -x, -e instructions:u -o $S/$t.perf $b --batch $S/$m.json --threads 2 > $S/$t.out 2> $S/$t.err
echo $? > $S/$t.DONE
