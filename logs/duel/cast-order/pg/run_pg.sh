#!/bin/bash
# T1-pass check: the draft arm with MTG_EE_DRAFT_PLAYOUT_GENERIC=1 (generic order inside beyond-horizon playouts) on the
# 21 draft-arm games that passed turn 1 with a castable mana piece. One job, 4 threads, RSS cap 8 GB (coordinator).
R=/workspaces/MagicDeckTester; W=$R/.claude/worktrees/duel-castorder; D=$R/build/scratch/duel/castorder/pg
BIN=$R/build/scratch/duel/castorder/bin/mtg.pg
mkdir -p $D/out/trace
env -u MTG_DUEL_CENSUS -u MTG_DUEL_NC_K -u MTG_DUEL_NC -u MTG_DUEL_AGREE -u MTG_DUEL_VIEWER_PROC \
  env -C $W MTG_PGO=0 MTG_RSS_CAP_GB=8 MTG_EE_DRAFT_PLAYOUT_GENERIC=1 $BIN --batch $D/manifest.json --threads 4 \
  --cards-json $W/src/cards/data/cards.json --game-log-dir $D/out --game-trace-dir $D/out/trace --resume \
  > $D/out/batch.out 2> $D/out/batch.err
echo "rc=$?" > $D/pg.DONE
