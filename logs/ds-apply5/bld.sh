#!/bin/bash
# usage: bld.sh <tag> [test]: wait 200 s (9p clock), build mtg (and mtg-test) in the lane, copy to $S/bin_<tag>
S=/workspaces/MagicDeckTester/build/scratch/ds-apply5
cd /workspaces/MagicDeckTester/.claude/worktrees/ds-apply5
sleep 200
T="env MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg"
[ "$2" = test ] && T="$T && env MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg-test"
flock /workspaces/MagicDeckTester/build/scratch/claude_build.lock bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- bash -c "$T" > $S/bld_$1.log 2>&1
rc=$?
[ $rc = 0 ] && cp build/Release/mtg $S/bin_$1
echo "rc=$rc" > $S/bld_$1.DONE
