#!/bin/bash
# usage: arm.sh <tag> <binary> <manifest> <threads> [ENV=VAL ...]
# one pooled batch, oracle level 2, perf stat instructions:u; flag lines cut to (class, ctx, plan, detail head).
S=/workspaces/MagicDeckTester/build/scratch/gal-oracle
cd /workspaces/MagicDeckTester/.claude/worktrees/gal-oracle
tag=$1; bin=$2; man=$3; thr=$4; shift 4
env MTG_PGO=0 MTG_MANA_ORACLE=2 MTG_MANA_ORACLE_HEAVY=1 "$@" perf stat -e instructions:u -x, -o $S/$tag.perfstat \
  $bin --batch $man --threads $thr > $S/$tag.out 2> >(awk '
    /^\[mana-oracle\] DECISION seed/ { print; next }
    /^\[mana-oracle\] DECISION-COST/ { print substr($0,1,1500); next }
    /^\[mana-oracle\] [A-Z-]+ seed=/ {
        i = index($0, " | board="); if (i > 0) { $0 = substr($0, 1, i-1) }
        print substr($0, 1, 900); next }
    /^===|SLOW-GAME|fed-zero-fold|MISMATCH|leftover-fold|pay-table-memo|rss-cap|abort|Abort|terminate/ { print; next }
  ' > $S/$tag.err)
echo done > $S/$tag.DONE
