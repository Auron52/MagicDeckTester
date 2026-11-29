#!/bin/bash
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
C="MTG_BP_REENUM_CENSUS=1 MTG_PLAN_LEDGER_STATS=1 MTG_BP_ENUM_PROBE=1 MTG_PLAN_POOL_STATS=1 MTG_ROLLOUT_STATS=1"
env MTG_PGO=0 MTG_MANA_ORACLE=2 MTG_MANA_ORACLE_ONLY_TURN=5 MTG_MANA_ORACLE_ONLY_MENU=32 MTG_MANA_ORACLE_HEAVY=1 $C \
  $S/mtg.lf --batch $S/m5.json --threads 1 > $S/cen5.out 2> >(grep -v '^\[mana-oracle\] \(DECISION\|PLAN-COST\|GATE-COST\) ' > $S/cen5.err)
env MTG_PGO=0 MTG_MANA_ORACLE=2 MTG_MANA_ORACLE_ONLY_TURN=4 MTG_MANA_ORACLE_ONLY_MENU=413 MTG_MANA_ORACLE_HEAVY=1 MTG_MANA_ORACLE_DECISION_S=60 $C \
  $S/mtg.lf --batch $S/m531.json --threads 1 > $S/cen531.out 2> >(grep -v '^\[mana-oracle\] \(DECISION\|PLAN-COST\|GATE-COST\) ' > $S/cen531.err)
echo "rc=$?" > $S/cen531.DONE
