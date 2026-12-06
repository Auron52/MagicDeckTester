#!/bin/bash
# run_batch.sh <tag> <manifest> [extra env assignments...]: one pooled batch under the box lock, frozen binary copy.
S=/workspaces/MagicDeckTester/build/scratch/wwelves/s5
tag=$1; man=$2; shift 2
cd /workspaces/MagicDeckTester/.claude/worktrees/wellwisher-elves || exit 1
cp build/Release/mtg $S/mtg.$tag
git rev-parse HEAD > $S/$tag.commit; git status --porcelain src >> $S/$tag.commit
flock /workspaces/MagicDeckTester/build/scratch/claude_box.lock \
  env MTG_RSS_CAP_GB=16 MTG_DUMP_WINS=1 "$@" $S/mtg.$tag --batch "$man" --threads "$(nproc)" \
  --game-log-dir $S/${tag}_wins > $S/$tag.out 2> $S/$tag.err
echo "rc=$?" > $S/$tag.done
