#!/bin/bash
# Start the arm-(a3) chain ONLY after the v4 chain (arms a/b/c) has finished: ee_replay_v4/ALL_DONE exists. NOT on
# BOX.lock freeing (the v4 chain releases the lock between passes; jumping in there would delay it).
# * ee_replay_v4/STOPPED appears (before ALL_DONE): write $A/WAITER_EXIT with a note and exit WITHOUT launching.
# * $A/HOLD exists when ALL_DONE is seen: wait (re-check every 5 min) instead of launching (coordinator 2026-12-03:
#   a double-block rerun of arms (a)/(b) on a new freeze may go ahead of (a3)).
# * Launch: setsid nohup chain.sh 1 (pid in $A/chain.pid), then $A/WAITER_LAUNCHED.
# usage: waiter.sh            (test overrides: A3_V4, A3_DIR, A3_CHAIN, A3_POLL, A3_HOLD_POLL)
set -u
V4=${A3_V4:-/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_v4}
A=${A3_DIR:-/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_a3}
CHAIN=${A3_CHAIN:-$A/chain.sh}
POLL=${A3_POLL:-60}
HOLD_POLL=${A3_HOLD_POLL:-300}
log() { echo "$(date -u +%FT%TZ) waiter: $*" >> $A/waiter.log; }
log "start (pid $$), watching $V4/ALL_DONE and $V4/STOPPED"
held=0
while true; do
  if [ -f $V4/STOPPED ] && [ ! -f $V4/ALL_DONE ]; then
    msg="$(date -u +%FT%TZ) v4 chain STOPPED ($(cat $V4/STOPPED 2>/dev/null)); (a3) NOT launched. Fix/resume the v4 chain, then start $A/waiter.sh again (or run $CHAIN 1 by hand once v4 is ALL_DONE)."
    echo "$msg" > $A/WAITER_EXIT
    log "$msg"
    exit 0
  fi
  if [ -f $V4/ALL_DONE ]; then
    if [ -f $A/HOLD ]; then
      if [ $held = 0 ]; then log "v4 ALL_DONE seen, but $A/HOLD exists: waiting (re-check every ${HOLD_POLL}s)"; held=1; fi
      sleep $HOLD_POLL
      continue
    fi
    break
  fi
  sleep $POLL
done
log "v4 ALL_DONE ($(cat $V4/ALL_DONE)); no HOLD: launching $CHAIN 1"
setsid nohup bash $CHAIN 1 > $A/chain.out 2>&1 < /dev/null &
echo $! > $A/chain.pid
echo "$(date -u +%FT%TZ) launched chain pid $(cat $A/chain.pid)" > $A/WAITER_LAUNCHED
log "launched chain pid $(cat $A/chain.pid)"
