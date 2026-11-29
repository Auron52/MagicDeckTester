#!/bin/bash
# armp1.sh: armp.sh on ONE thread (the determinism pair's second arm)
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
B=$1; L=$2; M=$3; T=$4; shift 4
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
env "$@" MTG_PGO=0 MTG_MANA_ORACLE=$L perf stat -x, -e instructions:u,task-clock -o $S/$T.perf $B --batch $M --threads 1 > $S/$T.out 2> >(grep -v '^\[mana-oracle\] \(DECISION\|PLAN-COST\|GATE-COST\) ' > $S/$T.err)
echo "rc=$?" > $S/$T.DONE
