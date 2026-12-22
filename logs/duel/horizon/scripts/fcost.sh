#!/bin/bash
# Forecast-length cost probe + lever byte-identity check (mkfcost.py; 18 games at shipped settings) in the small-job
# lane, 2 slots, on the frozen bin/mtg.hz. Runs after the leaf cost probe (cost.DONE) so this branch holds at most one
# lane job at a time. Markers: fcost.DONE (rc=...); fcost.SKIPPED if the chain stopped.
R=/workspaces/MagicDeckTester; W=$R/.claude/worktrees/duel-horizon; H=$R/build/scratch/duel/horizon
until [ -e $H/cost.DONE ] || [ -e $H/CHAIN.STOPPED ]; do sleep 60; done
[ -e $H/CHAIN.STOPPED ] && { echo "chain stopped" > $H/fcost.SKIPPED; exit 1; }
mkdir -p $H/fcost
env -u MTG_DUEL_CENSUS -u MTG_DUEL_NC_K -u MTG_DUEL_NC -u MTG_DUEL_AGREE -u MTG_DUEL_REAL_HIDDEN -u MTG_NCK_TRACE \
  env -C $W bash $R/scripts/box_lane.sh --slots 2 -- env MTG_PGO=0 $H/bin/mtg.hz --batch $H/fcost_manifest.json --threads 2 \
  --cards-json $W/src/cards/data/cards.json > $H/fcost/batch.out 2> $H/fcost/batch.err
echo "rc=$?" > $H/fcost.DONE
