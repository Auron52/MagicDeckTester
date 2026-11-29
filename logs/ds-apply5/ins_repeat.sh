#!/bin/bash
S=/workspaces/MagicDeckTester/build/scratch/ds-apply5; C=$S/cpu
cd /workspaces/MagicDeckTester/.claude/worktrees/ds-apply5
for r in 1 2; do for t in cut2 cut3; do for m in ds2_on ds2_off; do
  bash scripts/box_lane.sh --slots 2 --cap-gb 3 -- env MTG_PGO=0 MTG_BATCH_HEARTBEAT=0 MTG_SLOW_GAME_MS=0 perf stat -x, -e instructions:u -o $C/rep_${t}_${m}.txt $S/bin_$t --batch $C/$m.json --threads 2 > /dev/null 2>&1
  echo "rep$r $t $m $(grep instructions $C/rep_${t}_${m}.txt | cut -d, -f1)" >> $C/rep_all.txt
done; done; done
echo done > $C/rep.DONE
