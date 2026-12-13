#!/bin/bash
# usage: build_arms.sh <name>=<commit> ...   Builds each arm in the cg-chain worktree (incremental), copies mtg + cards.json.
S=/workspaces/MagicDeckTester/build/scratch/claude-cg-orchard
W=/workspaces/MagicDeckTester/.claude/worktrees/cg-chain
cd $W
for spec in "$@"; do
  name=${spec%%=*}; c=${spec#*=}
  if [ -x $S/arms/$name/mtg ]; then echo "$name exists, skip" >> $S/BUILD_STATUS; continue; fi
  git -c advice.detachedHead=false checkout -q --detach $c || { echo "$name checkout FAIL" >> $S/BUILD_STATUS; exit 1; }
  st=$(date +%s)
  bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb ${CAPGB:-5} -- ./build.sh release > $S/build-$name.log 2>&1
  rc=$?
  if [ $rc -ne 0 ]; then echo "$name BUILD FAIL rc=$rc" >> $S/BUILD_STATUS; exit 1; fi
  mkdir -p $S/arms/$name
  cp build/Release/mtg $S/arms/$name/mtg && cp src/cards/data/cards.json $S/arms/$name/cards.json
  echo "$c" > $S/arms/$name/COMMIT
  echo "$name=$c built secs=$(( $(date +%s)-st ))" >> $S/BUILD_STATUS
done
echo BUILDS-DONE >> $S/BUILD_STATUS
