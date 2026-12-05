#!/bin/bash
# usage: run.sh <outdir> <manifest> <bin> <cards> <threads> [extra env assignments...]
O=$1; M=$2; BIN=$3; CARDS=$4; T=$5; shift 5
W=/workspaces/MagicDeckTester/.claude/worktrees/duel
mkdir -p "$O"
env "$@" bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 6 -- env -C "$W" "$BIN" --batch "$M" --threads "$T" --cards-json "$CARDS" --game-log-dir "$O" > "$O/batch.out" 2> "$O/batch.err"
echo "rc=$?" > "$O/DONE"
