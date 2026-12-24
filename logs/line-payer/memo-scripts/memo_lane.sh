#!/bin/bash
# corpus (13 x 40, seed 7310001), 2 threads in the small-job lane: identity (memo off vs mtg.r3), verify, memo on.
# usage: memo_lane.sh BIN TAG 'arm|ENV=.. ENV=..' ...
set -u
cd /workspaces/MagicDeckTester/.claude/worktrees/line-payer-perf
S=/workspaces/MagicDeckTester/build/scratch/line-payer-perf
B=$1; TAG=$2; shift 2
export MTG_PGO=0 MTG_DUMP_WINS=1
for spec in "$@"; do
  a=${spec%%|*}; envs=${spec#*|}; [ "$envs" = "$spec" ] && envs=""
  env $envs /usr/bin/time -v $B --batch /workspaces/MagicDeckTester/build/scratch/line-payer/corpus.json --threads 2 > $S/$TAG.$a.out 2> $S/$TAG.$a.err
  sed -E 's/ ms=[0-9]+//; s/ cpu=[0-9]+//' $S/$TAG.$a.out | grep digest= | sort > $S/$TAG.$a.dig
  touch $S/$TAG.$a.DONE
done
touch $S/$TAG.DONE
