#!/bin/bash
# Stop-condition tests for ee_replay_a3/waiter.sh with fake dirs and a fake chain.
set -u
WAIT=/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_a3/waiter.sh
T=/workspaces/MagicDeckTester/build/scratch/ctrl-followon/waitertest
mkdir -p $T
printf '#!/bin/bash\necho "fake chain ran $1" > %s/CHAIN_RAN_$(basename $(dirname $0))\n' "$T" > $T/fakechain.sh
ok() { echo "PASS $*"; }
bad() { echo "FAIL $*"; }
for c in stopped hold done running doneandstopped; do
  mkdir -p $T/$c/v4 $T/$c/a
  find $T/$c -type f -delete
  cp $T/fakechain.sh $T/$c/a/chain.sh
done
export A3_POLL=1 A3_HOLD_POLL=1
# 1. STOPPED -> exits, note, no launch
A3_V4=$T/stopped/v4 A3_DIR=$T/stopped/a bash -c "touch $T/stopped/v4/STOPPED; bash $WAIT"
[ -f $T/stopped/a/WAITER_EXIT ] && [ ! -f $T/stopped/a/WAITER_LAUNCHED ] && ok "stopped: exit note, no launch" || bad stopped
# 2. ALL_DONE + HOLD -> waits; HOLD removed -> launches
touch $T/hold/v4/ALL_DONE $T/hold/a/HOLD
A3_V4=$T/hold/v4 A3_DIR=$T/hold/a bash $WAIT &
wp=$!
sleep 4
if kill -0 $wp 2>/dev/null && [ ! -f $T/hold/a/WAITER_LAUNCHED ]; then ok "hold: still waiting"; else bad "hold: did not wait"; fi
rm -f $T/hold/a/HOLD
sleep 4
[ -f $T/hold/a/WAITER_LAUNCHED ] && ok "hold released: launched" || bad "hold released"
sleep 1; ls $T/hold/a | grep -q CHAIN_RAN && ok "hold: chain ran" || bad "hold: chain did not run"
# 3. ALL_DONE, no HOLD -> launches at once
touch $T/done/v4/ALL_DONE
A3_V4=$T/done/v4 A3_DIR=$T/done/a bash $WAIT
sleep 1
[ -f $T/done/a/WAITER_LAUNCHED ] && ls $T/done/a | grep -q CHAIN_RAN && ok "done: launched" || bad done
# 4. nothing yet -> keeps waiting; then ALL_DONE -> launches
A3_V4=$T/running/v4 A3_DIR=$T/running/a bash $WAIT &
wp=$!
sleep 3
kill -0 $wp 2>/dev/null && [ ! -f $T/running/a/WAITER_LAUNCHED ] && ok "running: waits" || bad "running"
touch $T/running/v4/ALL_DONE
sleep 3
[ -f $T/running/a/WAITER_LAUNCHED ] && ok "running -> done: launched" || bad "running -> done"
# 5. ALL_DONE with a stale STOPPED from an earlier failure (resumed chain) -> launches
touch $T/doneandstopped/v4/ALL_DONE $T/doneandstopped/v4/STOPPED
A3_V4=$T/doneandstopped/v4 A3_DIR=$T/doneandstopped/a bash $WAIT
sleep 1
[ -f $T/doneandstopped/a/WAITER_LAUNCHED ] && ok "ALL_DONE beats a stale STOPPED" || bad "doneandstopped"
cat $T/*/a/waiter.log | tail -12
