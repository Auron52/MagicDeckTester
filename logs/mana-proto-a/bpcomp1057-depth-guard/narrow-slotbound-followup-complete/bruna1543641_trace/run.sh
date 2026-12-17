#!/bin/bash
# usage: run.sh <label> [KEY=VAL ...]   runs old and trial arms, sidecar env, extra flags
O=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna1543641-trace
BIN=${BIN:-/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-sidecar-slim/build/Release/mtg}
SRC=${SRC:-/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-sidecar-slim}
label=$1; shift
mkdir -p $O/$label
cd $SRC
for arm in old trial; do
 ( for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
   source $O/../bruna1543641-ablation/sidecar.env
   for kv in "$@"; do export "$kv"; done
   $BIN --batch $O/$arm.json --threads 1 --game-log-dir $O/$label/$arm > $O/$label/$arm.out 2> $O/$label/$arm.err ) &
done
wait
touch $O/$label/DONE
