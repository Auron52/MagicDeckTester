#!/bin/bash
# wait_any.sh <max minutes> <file> [<file> ...]: returns when any file exists, or after max minutes.
# Also logs the batch RSS of the current pass every 5 min to rss_watch.log.
R=/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_v4
max=$1; shift
end=$(( $(date +%s) + max * 60 ))
n=0
while [ "$(date +%s)" -lt "$end" ]; do
  for f in "$@"; do
    if [ -e "$f" ]; then echo "found $f at $(date -u +%T)"; exit 0; fi
  done
  if [ $((n % 10)) -eq 0 ]; then
    for p in $(ls -d $R/pass* 2>/dev/null); do
      if [ -f $p/batch.pid ] && [ ! -f $p/DONE ]; then
        bp=$(cat $p/batch.pid)
        # the launcher's pid is the bash -c wrapper; the mtg child holds the memory
        for c in $(cat /proc/$bp/task/*/children 2>/dev/null) ; do
          for cc in $c $(cat /proc/$c/task/*/children 2>/dev/null); do
            if grep -q mtg /proc/$cc/comm 2>/dev/null; then
              echo "$(date -u +%FT%TZ) $(basename $p) mtg $cc $(grep VmRSS /proc/$cc/status) $(free -g | sed -n 2p)" >> $R/rss_watch.log
            fi
          done
        done
      fi
    done
  fi
  n=$((n + 1))
  sleep 30
done
echo "timeout after $max min at $(date -u +%T)"
