#!/bin/bash
# T1-pass follow-up (lane job, 2 slots): build the worktree (MTG_NCK_VALUE_TIE + MTG_DUEL_STOP_AFTER_ROUND), then replay
# round 1 of the 21 T1-pass deals, both arms, with the value tie ON (vt/on), and 4 deals with it OFF as the identity
# control (vt/off: must reproduce the recorded T1 of CO_* in build/scratch/duel/castorder/ab). DONE: vt/vt.DONE.
# vt/rl: 5 draft-only T1-pass deals with MTG_EE_DRAFT_PG_RANGED_LAST=1 (Tutor / Presence at their last rung in playouts).
R=/workspaces/MagicDeckTester; W=$R/.claude/worktrees/duel-castorder; S=$R/build/scratch/duel/castorder; V=$S/vt
env -C $W ./build.sh > $V/build.log 2>&1
rc=$?
if [ $rc -ne 0 ]; then echo "build rc=$rc" > $V/vt.DONE; exit 0; fi
cp $R/build/wt/duel-castorder/Release/mtg $S/bin/mtg.vt
for arm in on off rl; do
  extra=""; [ $arm = on ] && extra="MTG_NCK_VALUE_TIE=1"; [ $arm = rl ] && extra="MTG_EE_DRAFT_PG_RANGED_LAST=1"
  env -u MTG_DUEL_CENSUS -u MTG_DUEL_NC_K -u MTG_DUEL_NC -u MTG_DUEL_AGREE -u MTG_DUEL_VIEWER_PROC \
    -u MTG_EE_DRAFT_PLAYOUT_GENERIC -u MTG_NCK_VALUE_TIE -u MTG_EE_DRAFT_PG_RANGED_LAST \
    env -C $W MTG_PGO=0 MTG_DUEL_STOP_AFTER_ROUND=1 $extra $S/bin/mtg.vt --batch $V/$arm/manifest.json --threads 2 \
    --cards-json $W/src/cards/data/cards.json --game-log-dir $V/$arm --game-trace-dir $V/$arm/trace \
    > $V/$arm/batch.out 2> $V/$arm/batch.err
  echo "$arm rc=$?" >> $V/vt.status
done
echo "done $(date -u +%FT%TZ)" > $V/vt.DONE
