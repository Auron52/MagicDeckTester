#!/bin/bash
# Arm (a3) pass chain (MTG_CTRL_CLOCK_SWINGS=3; a MEASUREMENT for the USER's "clock swings 2 vs 3" question).
# Pattern of ee_replay_v4/chain.sh for ONE arm: per pass, make --defer -> launch_pass_a3.sh (ONE mtg --batch at
# $(nproc), under BOX.lock) -> wait (kill -0 on the batch pid, then DONE) -> ingest. Stops when make reports 0 cells
# (ALL_DONE), or on a failed pass / ingest (STOPPED). Pause between passes: touch $A/HOLD.
# Scope = arms (b)/(c): ee50 x 20 gauntlet seeds, full only (--no-without), cap none, bodies schedule, --defer; policy
# = arm (a)'s (--ctrl-block rule --ctrl-attack hold) with --ctrl-clock-swings 3 (its own stamp) into its OWN cache dir
# mapping-v4-a3 (wip/ctrl-followon worktree), so it can never collide with arm (a)'s cells in mapping-v4.
# usage: chain.sh <first pass number>
# Test overrides (never for the real run): A3_DIR, A3_MAP, A3_EXTRA (extra make args), A3_LAUNCH.
set -u
F=/workspaces/MagicDeckTester/.claude/worktrees/ctrl-followon
CM=/workspaces/MagicDeckTester/.claude/worktrees/control-mode
A=${A3_DIR:-/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_a3}
MAP=${A3_MAP:-$F/logs/control-mode/mapping-v4-a3}
L=${A3_LAUNCH:-/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_a3/launch_pass_a3.sh}
SB=$CM/logs/control-mode/schedule/v4/Enchanted_Evening.bodies.json
C="--schedule $SB --baseline-dir $CM/logs/control-mode/baseline40-v4 --mapping-dir $MAP --cap none --gauntlet-seeds 20"
ARGS="--games-subset $CM/logs/control-mode/subsets/ee50.json --no-without --ctrl-block rule --ctrl-attack hold --ctrl-clock-swings 3 ${A3_EXTRA:-}"
N=$1
log() { echo "$(date -u +%FT%TZ) $*" >> $A/chain.log; }
log "a3 chain start at pass $N (pid $$)"
while true; do
  while [ -f $A/HOLD ]; do sleep 60; done
  free -g | sed -n 2p | sed "s/^/$(date -u +%FT%TZ) pass$N pre free -g: /" >> $A/chain.log
  P=$A/pass$N
  if [ -f $P/meta.json ] && [ -f $P/make.txt ]; then
    out=$(grep -m1 " jobs, " $P/make.txt)
  else
    out=$(env -C $F python3 scripts/control_replay.py make $P $C $ARGS --defer > $P.make.tmp 2>&1; grep -m1 " jobs, " $P.make.tmp)
    mkdir -p $P; mv $P.make.tmp $P/make.txt
  fi
  log "pass$N make: $out"
  cells=$(echo "$out" | sed -n 's/^[0-9]* jobs, \([0-9]*\) cells.*/\1/p')
  if [ -z "$cells" ]; then log "pass$N: make output not understood: STOP"; echo "make pass$N" > $A/STOPPED; exit 1; fi
  if [ "$cells" = "0" ]; then log "make reports 0 cells at pass $N: COMPLETE"; echo $N > $A/ALL_DONE; exit 0; fi
  if [ ! -f $P/DONE ]; then
    if ! bash $L $P >> $A/chain.log 2>&1; then log "pass$N launcher refused: STOP"; echo "launch pass$N" > $A/STOPPED; exit 1; fi
    PID=$(cat $P/batch.pid)
    log "pass$N launched pid $PID"
    while kill -0 $PID 2>/dev/null; do sleep 30; done
    while [ ! -f $P/DONE ]; do sleep 5; done
  fi
  rc=$(cat $P/DONE)
  log "pass$N DONE=$rc"
  if [ "$rc" != "0" ]; then echo "pass$N rc $rc" > $A/STOPPED; exit 1; fi
  if [ ! -f $P/INGESTED ]; then
    res=$(env -C $F python3 scripts/control_replay.py ingest $P --mapping-dir $MAP --consumers "Enchanted Evening" 2>&1 | tail -1)
    log "pass$N ingest: $res"
    case "$res" in ingested*) echo "$res" > $P/INGESTED ;; *) echo "ingest pass$N" > $A/STOPPED; exit 1 ;; esac
    case "$res" in *INCOMPLETE*) echo "ingest pass$N incomplete" > $A/STOPPED; exit 1 ;; esac
  fi
  echo $N > $A/LAST_PASS
  N=$((N+1))
done
