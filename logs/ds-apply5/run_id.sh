#!/bin/bash
# usage: run_id.sh <bin tag>: the identity set (DS on-arm A/B jobs, 6000 games) at 2 threads in the lane
S=/workspaces/MagicDeckTester/build/scratch/ds-apply5
cd /workspaces/MagicDeckTester/.claude/worktrees/ds-apply5
bash scripts/box_lane.sh --slots 2 --cap-gb 3 -- env MTG_PGO=0 MTG_BATCH_HEARTBEAT=0 MTG_SLOW_GAME_MS=0 $S/bin_$1 --batch $S/id/id_ds.json --threads 2 > $S/id/id_$1.out 2> $S/id/id_$1.err
echo "rc=$?" > $S/id/id_$1.DONE
