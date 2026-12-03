#!/bin/bash
# runaway.sh <tag> <cap GB>: run memtest/single_<tag>.json alone, 1 thread, under MTG_RSS_CAP_GB=<cap>; sample RSS every 5 s.
set -u
W=/workspaces/MagicDeckTester/.claude/worktrees/control-mode
T=/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_v4/memtest
FROZEN=/workspaces/MagicDeckTester/build/frozen/control-mode/1097c7d98be3
tag=$1; cap=$2
D=$T/r_${tag}_cap$cap
mkdir -p $D
export MTG_HEURISTIC_DEFAULTS_FILE=$FROZEN/src/ai/data/heuristic_defaults.env
export MTG_RSS_CAP_GB=$cap
/usr/bin/time -v env -C $W $FROZEN/mtg --batch $T/single_$tag.json --cards-json $FROZEN/cards.json --threads 1 --game-log-dir $D > $D/batch.out 2> $D/batch.err &
tp=$!
sleep 1
mp=$(cat /proc/$tp/task/*/children 2>/dev/null | awk '{print $1}')
s=0
while kill -0 $tp 2>/dev/null; do
  echo "$s $(grep VmRSS /proc/$mp/status 2>/dev/null | awk '{print $2}') $(free -g | sed -n 2p | awk '{print $7}')" >> $D/rss.txt
  sleep 5; s=$((s + 5))
done
wait $tp
echo "rc $?" > $D/DONE
