#!/bin/bash
# usage: run28.sh <tag> [ENV=VAL ...]   census over the sample, current Release binary
cd /workspaces/MagicDeckTester/.claude/worktrees/maze-sparse-rc
S=/workspaces/MagicDeckTester/build/scratch/maze-sparse-rc
tag=$1; BIN=$2; shift 2
for k in ${KS:-maze_sparse maze_live storage treefolk bloodsun}; do
  env MTG_CROSSING_LAND_STATS=1 "$@" $BIN --batch $S/census_$k.manifest.json --threads 2 --game-log-dir $S/census_${tag}_$k.wins > $S/census_${tag}_$k.log 2> $S/census_${tag}_$k.err
  echo "$k $(grep played= $S/census_${tag}_$k.log | sed 's/ ms=.*//') | $(grep '\[crossing-land\] unpinned' $S/census_${tag}_$k.err)"
done > $S/census_$tag.txt 2>&1
touch $S/census_$tag.DONE
