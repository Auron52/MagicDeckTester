#!/bin/bash
# run_batch.sh <tag> <manifest> [ENV=..]: one pooled batch under the box lock, frozen binary copy, per-game traces.
S=/workspaces/MagicDeckTester/build/scratch/wwelves/s5b
tag=$1; man=$2; shift 2
cd /workspaces/MagicDeckTester/.claude/worktrees/wellwisher-elves || exit 1
cp build/Release/mtg $S/mtg.$tag
git rev-parse HEAD > $S/$tag.commit; git status --porcelain src >> $S/$tag.commit
flock /workspaces/MagicDeckTester/build/scratch/claude_box.lock \
  env MTG_RSS_CAP_GB=16 MTG_DUMP_WINS=1 "$@" $S/mtg.$tag --batch "$man" --threads "$(nproc)" \
  --game-trace-dir $S/${tag}_tr > $S/$tag.out 2> $S/$tag.err
echo "rc=$?" > $S/$tag.done
