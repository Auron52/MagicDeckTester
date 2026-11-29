#!/bin/bash
# usage: ins2.sh <bin tag>: perf stat instructions:u, the 4 CPU manifests (ds/nd x off/on) at 2 threads, in the lane
S=/workspaces/MagicDeckTester/build/scratch/ds-apply5
C=$S/cpu
cd /workspaces/MagicDeckTester/.claude/worktrees/ds-apply5
b=$S/bin_$1
for m in ${MANIFESTS:-ds_off ds_on nd_off nd_on}; do
  bash scripts/box_lane.sh --slots 2 --cap-gb 3 -- env MTG_PGO=0 MTG_BATCH_HEARTBEAT=0 MTG_SLOW_GAME_MS=0 perf stat -x, -e instructions:u -o $C/ins_$1_$m.txt $b --batch $C/$m.json --threads 2 > $C/ins_$1_$m.out 2> $C/ins_$1_$m.err
  echo "$1 $m $(grep instructions $C/ins_$1_$m.txt | cut -d, -f1)" >> $C/ins2_all.txt
done
echo done > $C/ins2_$1${DONE_SUFFIX}.DONE
