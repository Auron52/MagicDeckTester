#!/bin/bash
# WP-A paired A/B (535 jobs, one pooled batch) on mtg.wpa2 (ac2f001ea). Re-chained 2026-12-22 (USER priority: small-set census first):
# waits for the census (build/scratch/duel/int/census/queue_census.sh, PID 1365983, marker batch.DONE), then runs under BOTH box locks.
# MTG_PGO=0, MTG_RSS_CAP_GB=20, --threads $(nproc), --resume. Markers: locks.HELD (start time), batch.DONE (rc).
R=/workspaces/MagicDeckTester; W=$R/.claude/worktrees/rs1-wpa; D=$R/build/scratch/duel/review-set1/wpa/ab
BIN=$R/build/scratch/duel/review-set1/wpa/mtg.wpa2
WAIT_PID=1365983; WAIT_DONE=$R/build/scratch/duel/int/census/batch.DONE
mkdir -p $D/logs $D/trace; rm -f $D/batch.DONE $D/locks.HELD
echo "queued $(date -u +%FT%TZ)" >> $D/lock.log
while [ ! -e $WAIT_DONE ]; do sleep 60; done   # marker-only (parent 12-22: PID waits broke twice on requeues)
echo "census done/gone $(date -u +%FT%TZ); waiting for locks" >> $D/lock.log
. $D/envunset.sh
NT=$(nproc)
flock $R/build/scratch/claude_box.lock flock $R/build/scratch/control-mode/BOX.lock bash -c "
  date -u +%FT%TZ > $D/locks.HELD
  echo \"locks held \$(date -u +%FT%TZ) threads=$NT\" >> $D/lock.log
  env $UNSET env -C $W MTG_PGO=0 MTG_RSS_CAP_GB=20 $BIN --batch $D/manifest.json --threads $NT \
    --cards-json $W/src/cards/data/cards.json --game-log-dir $D/logs --game-trace-dir $D/trace --resume \
    >> $D/batch.out 2>> $D/batch.err
  echo rc=\$? > $D/batch.DONE"
echo "done $(date -u +%FT%TZ)" >> $D/lock.log
