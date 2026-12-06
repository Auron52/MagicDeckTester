#!/bin/bash
# run_batch.sh <tag> <manifest> [ENV=..]: one pooled batch from THIS worktree's build, frozen binary copy, per-game
# [win] lines (MTG_DUMP_WINS=1). Scratch on the build volume; run only when no other big batch is running.
S=/workspaces/MagicDeckTester/build/scratch/castorder
tag=$1; man=$2; shift 2
cd /workspaces/MagicDeckTester/.claude/worktrees/elves-castorder || exit 1
cp build/Release/mtg $S/mtg.$tag
git rev-parse HEAD > $S/$tag.commit; git status --porcelain src >> $S/$tag.commit
env MTG_RSS_CAP_GB=${MTG_RSS_CAP_GB:-20} MTG_DUMP_WINS=1 "$@" $S/mtg.$tag --batch "$man" --threads "$(nproc)" > $S/$tag.out 2> $S/$tag.err
echo "rc=$?" > $S/$tag.done
