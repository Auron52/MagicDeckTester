#!/bin/bash
# Runs each arm as soon as build_arms.sh has produced it (16 threads beside the sibling's 8-thread d8 b0 run).
S=/workspaces/MagicDeckTester/build/scratch/claude-cg-orchard
for arm in "$@"; do
  while [ ! -f $S/arms/$arm/COMMIT ]; do
    grep -q "FAIL" $S/BUILD_STATUS && { echo "build failure, stop" >> $S/runs/r1/AUTO; exit 1; }
    sleep 30
  done
  NOLOCK=1 MTG_RSS_CAP_GB=8 $S/tools/run_arms.sh r1 16 $arm
  echo "$arm ran $(date -u +%H:%M)" >> $S/runs/r1/AUTO
done
echo AUTO-DONE >> $S/runs/r1/AUTO
