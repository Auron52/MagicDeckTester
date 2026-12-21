#!/bin/bash
# Control (lane, 1 slot): the recorded CO_draft__burn__05 on the NEW binary with the lever OFF -- must reproduce
# digest 0dd46536a787ba9d and the recorded trace.
R=/workspaces/MagicDeckTester; W=$R/.claude/worktrees/duel-castorder; D=$R/build/scratch/duel/castorder/pg
BIN=$R/build/scratch/duel/castorder/bin/mtg.pg
mkdir -p $D/ctl/trace
bash $R/scripts/box_lane.sh --slots 1 --cap-gb 8 -- env -u MTG_DUEL_CENSUS -u MTG_DUEL_NC_K -u MTG_DUEL_NC -u MTG_DUEL_AGREE \
  -u MTG_DUEL_VIEWER_PROC -u MTG_EE_DRAFT_PLAYOUT_GENERIC env -C $W MTG_PGO=0 MTG_RSS_CAP_GB=8 $BIN --batch $D/control.json \
  --threads 1 --cards-json $W/src/cards/data/cards.json --game-log-dir $D/ctl --game-trace-dir $D/ctl/trace \
  > $D/ctl/batch.out 2> $D/ctl/batch.err
echo "rc=$?" > $D/ctl.DONE
