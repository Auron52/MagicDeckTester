#!/bin/bash
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
until [ -f $S/bld_pg.DONE ]; do sleep 20; done
grep -q "rc=0" $S/bld_pg.DONE || { echo "build failed" > $S/chain4.DONE; exit 1; }
strings $S/mtg.pg | grep -q "GROUPED BY" && echo "note: comment string?" >/dev/null
bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- bash $S/stage4.sh > $S/lane_stage4.log 2>&1
echo done > $S/chain4.DONE
