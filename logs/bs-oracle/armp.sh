#!/bin/bash
# armp.sh <bin> <oracle level> <manifest> <tag> [ENV=VAL...]: arm.sh (2 threads) under perf stat (instructions:u is
# load-independent; CPU time moves with box load); counts in $S/<tag>.perf; DONE $S/<tag>.DONE
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
B=$1; L=$2; M=$3; T=$4; shift 4
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
env "$@" MTG_PGO=0 MTG_MANA_ORACLE=$L perf stat -x, -e instructions:u,task-clock -o $S/$T.perf $B --batch $M --threads 2 > $S/$T.out 2> >(grep -v '^\[mana-oracle\] \(DECISION\|PLAN-COST\|GATE-COST\) ' > $S/$T.err)
echo "rc=$?" > $S/$T.DONE
