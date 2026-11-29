#!/bin/bash
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
env MTG_PGO=0 MTG_MANA_ORACLE=2 MTG_MANA_ORACLE_ONLY_TURN=5 MTG_MANA_ORACLE_ONLY_MENU=32 MTG_MANA_ORACLE_HEAVY=1 MTG_BP_ENUM_CACHE_CAP=1000000 \
  MTG_BP_REENUM_CENSUS=1 MTG_PLAN_LEDGER_STATS=1 MTG_BP_ENUM_PROBE=1 MTG_PLAN_POOL_STATS=1 \
  $S/mtg.lf --batch $S/m5.json --threads 1 > $S/cap5.out 2> >(grep -v '^\[mana-oracle\] \(DECISION\|PLAN-COST\|GATE-COST\) ' > $S/cap5.err)
echo "rc=$?" > $S/cap5.DONE
