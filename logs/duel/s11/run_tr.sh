#!/bin/bash
# like run.sh but with --game-trace-dir (the "own" mulligan route)
O=$1; M=$2; BIN=$3; CARDS=$4; T=$5; shift 5
W=/workspaces/MagicDeckTester/.claude/worktrees/duel
mkdir -p "$O/trace"
env "$@" bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 6 -- env -C "$W" "$BIN" --batch "$M" --threads "$T" --cards-json "$CARDS" --game-log-dir "$O" --game-trace-dir "$O/trace" > "$O/batch.out" 2> "$O/batch.err"
echo "rc=$?" > "$O/DONE"
