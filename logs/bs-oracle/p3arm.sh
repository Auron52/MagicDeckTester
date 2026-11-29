#!/bin/bash
# p3arm.sh <bin> <tag> [ENV=VAL...]: g263, g111, g167 one at a time, 1 thread, oracle 2, HEAVY=1, under perf stat
# (user instructions: load-independent). Outputs $S/<tag>_<g>.{out,err,perf}; DONE $S/<tag>.DONE
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
B=$1; T=$2; shift 2
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
for g in ${P3_GAMES:-g263 g111 g167}; do
  env "$@" MTG_PGO=0 MTG_MANA_ORACLE=2 MTG_MANA_ORACLE_HEAVY=1 perf stat -x, -e instructions:u,task-clock -o $S/${T}_$g.perf \
    $B --batch $S/m1_$g.json --threads 1 > $S/${T}_$g.out 2> >(grep -v '^\[mana-oracle\] \(DECISION\|PLAN-COST\|GATE-COST\) ' > $S/${T}_$g.err)
done
echo "rc=$?" > $S/$T.DONE
