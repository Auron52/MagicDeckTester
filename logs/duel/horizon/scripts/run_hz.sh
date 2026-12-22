#!/bin/bash
# HORIZON CENSUS stage 2 (BIG job): 52 deals x 6 counterfactual arms on the predicted loser (mkman.py), on the frozen
# duel-horizon binary (bin/mtg.hz). Queues BEHIND the duel-int census chain (int/census/batch.DONE), then takes BOTH box
# locks; --threads $(nproc), MTG_PGO=0 (frozen copy), MTG_RSS_CAP_GB=20, --resume, logs + traces, MTG_NCK_TRACE=1.
# Markers: queued.log, locks.HELD, hz.DONE (rc=...).
R=/workspaces/MagicDeckTester; W=$R/.claude/worktrees/duel-horizon; H=$R/build/scratch/duel/horizon
BIN=$H/bin/mtg.hz
UNSET="-u MTG_DUEL_CENSUS -u MTG_DUEL_NC_K -u MTG_DUEL_NC -u MTG_DUEL_AGREE -u MTG_DUEL_VIEWER_PROC -u MTG_DUEL_VIEWER_CPU \
 -u MTG_DUEL_DELUGE_RANKS -u MTG_DUEL_DELUGE_LTP -u MTG_DUEL_DELUGE_FETCH -u MTG_DUEL_DELUGE_CYCLE -u MTG_NC_REDRAW_SEEN \
 -u MTG_DUEL_WAVE_MODEL -u MTG_DUEL_HEX_TAX_ORDER -u MTG_DUEL_WAVE_LOOP_HOLD -u MTG_DUEL_WAVE_LOOP_REFUND \
 -u MTG_DUEL_ALT_LAZY -u MTG_DUEL_LIVE_XAI -u MTG_DUEL_OWN_END_SWEEP_TIES -u MTG_DUEL_REAL_HIDDEN -u MTG_DUEL_SWEEP_KEYS_DIAG \
 -u MTG_DUEL_THREAD_POOL -u MTG_DUEL_WINDOW_DIAG -u MTG_DUEL_WINDOW_PROBE -u MTG_DUEL_WIRE_LOOPBACK \
 -u MTG_DUEL_FETCH_DEFER -u MTG_EE_LANDDROP_P1 -u MTG_EE_LANDDROP_P2 -u MTG_DUEL_THREAT_ORDER -u MTG_DUEL_MER2 -u MTG_DUEL_MER3 \
 -u MTG_DUEL_MER4 -u MTG_DUEL_LIFE_TIE -u MTG_DUEL_STOMPY_ST3 -u MTG_DUEL_CYCLE_NEEDS_REPLACER -u MTG_DUEL_SAC_VALUE_ORDER"
O=$H/hz
mkdir -p $O/logs $O/trace
echo "queued $(date -u +%FT%TZ) behind int/census/batch.DONE" >> $O/queued.log
until [ -e $R/build/scratch/duel/int/census/batch.DONE ]; do sleep 120; done
echo "int census done $(date -u +%FT%TZ); waiting for the box locks" >> $O/queued.log
flock $R/build/scratch/claude_box.lock flock $R/build/scratch/control-mode/BOX.lock bash -c "
  date -u +%FT%TZ > $O/locks.HELD
  free -g >> $O/queued.log
  NT=\$(nproc)
  env $UNSET env -C $W MTG_PGO=0 MTG_RSS_CAP_GB=20 MTG_NCK_TRACE=1 $BIN --batch $H/hz_manifest.json --threads \$NT \
    --cards-json $W/src/cards/data/cards.json --game-log-dir $O/logs --game-trace-dir $O/trace --resume \
    >> $O/batch.out 2>> $O/batch.err
  echo rc=\$? > $O/hz.DONE"
echo "done $(date -u +%FT%TZ)" >> $O/queued.log
