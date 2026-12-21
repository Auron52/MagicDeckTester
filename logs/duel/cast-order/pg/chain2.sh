#!/bin/bash
# Waits for the coordinator's box build (PID 1282609), checks it, installs the binary, then launches the T1 check
# (direct, 4 threads) and the lane control. Markers: pg/chain.status, pg/pg.DONE, pg/ctl.DONE.
S=/workspaces/MagicDeckTester/build/scratch/duel/castorder; B=/workspaces/MagicDeckTester/build/wt/duel-castorder/Release/mtg
while kill -0 1282609 2>/dev/null; do sleep 30; done
if ! grep -q "FAILED:" $S/t1build.box.log 2>/dev/null && [ -x $B ] && [ $B -nt /workspaces/MagicDeckTester/.claude/worktrees/duel-castorder/src/ai/DecisionProviders.cpp ]; then
  cp $B $S/bin/mtg.pg
  echo "build ok $(date -u +%FT%TZ); launching" > $S/pg/chain.status
  nohup bash $S/pg/run_pg.sh > /dev/null 2>&1 & echo $! > $S/pg/run.pid
  nohup bash $S/pg/run_ctl.sh > /dev/null 2>&1 & echo $! > $S/pg/ctl.pid
else
  echo "BUILD FAILED or stale binary $(date -u +%FT%TZ): see t1build.box.log" > $S/pg/chain.status
fi
