#!/bin/bash
# K census on the tip-src binary (bin/mtg.tip = rs1-burn build, HEAD:src d146a72c clean): ONE pooled batch, small-job
# lane (2 slots, --threads 2), MTG_NCK_TRACE=1 (stderr only; trace2census.py rebuilds per-decision lines).
R=/workspaces/MagicDeckTester; S=$R/build/scratch/duel/kcensus; D=$S/tr; W=$R/.claude/worktrees/duel-kcensus
mkdir -p $D/out/trace
rm -f $D/batch.DONE
bash $R/scripts/box_lane.sh --slots 2 --cap-gb 8 -- \
  env -u MTG_DUEL_CENSUS -u MTG_DUEL_NC_K -u MTG_DUEL_NC -u MTG_DUEL_AGREE -u MTG_DUEL_VIEWER_PROC -u MTG_NCK_CENSUS \
  env -C $W MTG_NCK_TRACE=1 $S/bin/mtg.tip --batch $S/manifest.json --threads 2 --cards-json $W/src/cards/data/cards.json \
    --game-log-dir $D/out --game-trace-dir $D/out/trace --resume > $D/out/batch.out 2> $D/out/batch.err
echo "rc=$?" > $D/batch.DONE
