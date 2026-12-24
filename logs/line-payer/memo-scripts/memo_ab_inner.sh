#!/bin/bash
# All arms back to back on one manifest, inside ONE hold of the big-run lock (see memo_ab.sh).
# usage: memo_ab_inner.sh MANIFEST TAG THREADS BIN 'arm|ENV=.. ENV=..' ...
set -u
cd /workspaces/MagicDeckTester/.claude/worktrees/line-payer-perf
S=/workspaces/MagicDeckTester/build/scratch/line-payer-perf
M=$1; TAG=$2; T=$3; B=$4; shift 4
export MTG_PGO=0 MTG_DUMP_WINS=1
for spec in "$@"; do
  a=${spec%%|*}; envs=${spec#*|}; [ "$envs" = "$spec" ] && envs=""
  echo "$(date -u +%FT%TZ) start $a" >> $S/$TAG.log
  env $envs /usr/bin/time -v $B --batch $M --threads $T > $S/$TAG.$a.out 2> $S/$TAG.$a.err
  sed -E 's/ ms=[0-9]+//; s/ cpu=[0-9]+//' $S/$TAG.$a.out | grep digest= | sort > $S/$TAG.$a.dig
  echo "$(date -u +%FT%TZ) done $a" >> $S/$TAG.log
  touch $S/$TAG.$a.DONE
done
touch $S/$TAG.DONE
