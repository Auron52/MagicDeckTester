#!/bin/bash
# bld.sh <tag>: build Release mtg in the bs-oracle worktree (2 jobs), copy to $S/mtg.<tag>; DONE marker $S/bld_<tag>.DONE
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
T=$1
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
sleep 200
flock /workspaces/MagicDeckTester/build/scratch/claude_build.lock bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- bash -c 'env MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg' > $S/build-$T.log 2>&1
rc=$?
[ $rc = 0 ] && cp build/Release/mtg $S/mtg.$T
echo "rc=$rc" > $S/bld_$T.DONE
