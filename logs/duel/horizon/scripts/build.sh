#!/bin/bash
W=/workspaces/MagicDeckTester/.claude/worktrees/duel-horizon
env -C $W bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 -- ./build.sh > /workspaces/MagicDeckTester/build/scratch/duel/horizon/build.log 2>&1
echo "rc=$?" > /workspaces/MagicDeckTester/build/scratch/duel/horizon/build.DONE
