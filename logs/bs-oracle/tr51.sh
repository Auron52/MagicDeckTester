#!/bin/bash
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
env MTG_PGO=0 MTG_MANA_ORACLE=2 MTG_MANA_ORACLE_ONLY_TURN=4 MTG_MANA_ORACLE_ONLY_MENU=186 MTG_MANA_ORACLE_HEAVY=1 MTG_MANA_ORACLE_DECISION_S=60 \
  MTG_ORACLE_PAY_PROBES_TRACE=1 MTG_MANA_ORACLE_COST_TRACE=1 MTG_BP_REENUM_CENSUS=1 MTG_PLAN_LEDGER_STATS=1 MTG_BP_ENUM_PROBE=1 \
  $S/mtg.lf --batch $S/m51.json --threads 1 > $S/tr51.out 2> $S/tr51.err
echo "rc=$?" > $S/tr51.DONE
