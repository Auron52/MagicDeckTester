#!/bin/bash
# v4 arms (a) (b) (c) pass chain: per pass, make --defer for each arm still open -> pool into ONE manifest ->
# launch_pass_v4.sh (ONE mtg --batch at $(nproc), under BOX.lock) -> wait (kill -0 on the batch pid, then DONE) ->
# split per arm -> ingest each arm. Stops when every arm's make reports 0 cells (ALL_DONE), or on a failed pass
# (STOPPED). Pause between passes: touch $R/HOLD (the chain waits until it is removed).
# usage: chain.sh <first pass number>
set -u
W=/workspaces/MagicDeckTester/.claude/worktrees/control-mode
R=/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_v4
L=/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay/launch_pass_v4.sh
SB=logs/control-mode/schedule/v4/Enchanted_Evening.bodies.json
C="--schedule $SB --baseline-dir logs/control-mode/baseline40-v4 --mapping-dir logs/control-mode/mapping-v4 --cap none --gauntlet-seeds 20"
SUB="--games-subset logs/control-mode/subsets/ee50.json --no-without"
declare -A ARGS
ARGS[a]="--ctrl-block rule --ctrl-attack hold"
ARGS[b]="$SUB --ctrl-block rule --ctrl-attack all"
ARGS[c]="$SUB --ctrl-block none"
N=$1
log() { echo "$(date -u +%FT%TZ) $*" >> $R/chain.log; }
log "chain start at pass $N (pid $$)"
while true; do
  while [ -f $R/HOLD ]; do sleep 60; done
  free -g | sed -n 2p | sed "s/^/$(date -u +%FT%TZ) pass$N pre free -g: /" >> $R/chain.log
  OPEN=(); QTOT=0
  for arm in a b c; do
    D=$R/${arm}_pass$N
    if [ -f $D/meta.json ] && [ -f $D/make.txt ]; then
      out=$(grep -m1 " jobs, " $D/make.txt)
    else
      out=$(env -C $W python3 scripts/control_replay.py make $D $C ${ARGS[$arm]} --defer > $D.make.tmp 2>&1; grep -m1 " jobs, " $D.make.tmp)
      mkdir -p $D; mv $D.make.tmp $D/make.txt
    fi
    log "pass$N arm $arm make: $out"
    cells=$(echo "$out" | sed -n 's/^[0-9]* jobs, \([0-9]*\) cells.*/\1/p')
    if [ -z "$cells" ]; then log "pass$N arm $arm: make output not understood: STOP"; echo "make $arm" > $R/STOPPED; exit 1; fi
    # QUARANTINE (2026-12-03): cells listed in $R/QUARANTINE.json (runaway-memory games) are held out of the pooled
    # passes (pool.py adds them to skip_games); an arm whose remaining cells are all quarantined is not opened.
    q=$(python3 $R/pool.py qcount $R $N $arm)
    if [ "$q" != "0" ]; then log "pass$N arm $arm: $q quarantined cell(s) held out"; QTOT=$((QTOT + q)); fi
    if [ "$cells" != "$q" ]; then OPEN+=($arm); fi
  done
  if [ ${#OPEN[@]} -eq 0 ]; then
    if [ "$QTOT" != "0" ]; then
      log "pass $N: only $QTOT quarantined cell(s) remain: QUARANTINE_ONLY (play them by hand, then restart the chain for ALL_DONE)"
      echo $N > $R/QUARANTINE_ONLY; exit 0
    fi
    log "every arm's make reports 0 cells at pass $N: COMPLETE"; echo $N > $R/ALL_DONE; exit 0
  fi
  P=$R/pass$N
  if [ ! -f $P/DONE ]; then
    python3 $R/pool.py pool $R $N ${OPEN[@]} >> $R/chain.log 2>&1
    $L $P >> $R/chain.log 2>&1
    PID=$(cat $P/batch.pid)
    log "pass$N launched pid $PID arms ${OPEN[*]}"
    while kill -0 $PID 2>/dev/null; do sleep 30; done
    while [ ! -f $P/DONE ]; do sleep 5; done
  fi
  rc=$(cat $P/DONE)
  log "pass$N DONE=$rc"
  if [ "$rc" != "0" ]; then echo "pass$N rc $rc" > $R/STOPPED; exit 1; fi
  python3 $R/pool.py split $R $N ${OPEN[@]} >> $R/chain.log 2>&1
  for arm in ${OPEN[@]}; do
    if [ ! -f $R/${arm}_pass$N/INGESTED ]; then
      res=$(env -C $W python3 scripts/control_replay.py ingest $R/${arm}_pass$N --mapping-dir logs/control-mode/mapping-v4 --consumers "Enchanted Evening" 2>&1 | tail -1)
      log "pass$N arm $arm ingest: $res"
      case "$res" in ingested*) echo "$res" > $R/${arm}_pass$N/INGESTED ;; *) echo "ingest $arm pass$N" > $R/STOPPED; exit 1 ;; esac
      case "$res" in *INCOMPLETE*)
        # accepted only when the missing cells are exactly this arm's quarantined ones (pass<N>/quarantined.json)
        got=$(echo "$res" | sed -n 's/^ingested \([0-9]*\) \/ \([0-9]*\) cells.*/\1 \2/p')
        held=$(python3 -c "import json,sys; print(json.load(open(sys.argv[1])).get(sys.argv[2], 0))" $R/pass$N/quarantined.json $arm 2>/dev/null)
        miss=$(echo "$got" | awk '{print $2 - $1}')
        if [ -n "$got" ] && [ -n "$held" ] && [ "$miss" = "$held" ]; then
          log "pass$N arm $arm: INCOMPLETE by exactly its $held quarantined cell(s): accepted"
        else
          echo "ingest $arm pass$N incomplete" > $R/STOPPED; exit 1
        fi ;;
      esac
    fi
  done
  echo $N > $R/LAST_PASS
  N=$((N+1))
done
