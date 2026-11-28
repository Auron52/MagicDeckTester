#!/bin/bash
# stage4: the grouped Pareto admission (mtg.pg) against the compact scan (mtg.pf); uncapped by the unit backstop
# (prices 0) to read CPU against the counts it prices; then check modes on mtg.pg.
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
one() { # one <bin> <tag> <manifest> <turn> <menu> [ENV=VAL...]
  local B=$1 T=$2 M=$3 TU=$4 ME=$5; shift 5
  env "$@" MTG_PGO=0 MTG_MANA_ORACLE=2 MTG_MANA_ORACLE_ONLY_TURN=$TU MTG_MANA_ORACLE_ONLY_MENU=$ME MTG_MANA_ORACLE_HEAVY=1 \
    perf stat -x, -e instructions:u -o $S/$T.ins $S/$B --batch $M --threads 1 > $S/$T.out 2> >(grep -E "DECISION-COST|^=== MANA ORACLE|MISMATCH|^\[pay-probes\]" > $S/$T.err)
}
Z="MTG_ORACLE_BACKSTOP_PAIR_NS=0 MTG_ORACLE_BACKSTOP_FRONT_NS=0"
one mtg.pg s4_g5_pg $S/m5.json 5 32 $Z &
one mtg.pf s4_g5_pf $S/m5.json 5 32 $Z &
wait
one mtg.pg s4_g531_pg $S/m531.json 4 413 $Z MTG_MANA_ORACLE_DECISION_S=300 &
one mtg.pg s4_g51_pg $S/m51.json 4 186 $Z MTG_MANA_ORACLE_DECISION_S=300 &
wait
one mtg.pg s4_g5_chk $S/m5.json 5 32 $Z MTG_ORACLE_BP_RETAIN_CHECK=1 MTG_ORACLE_PARETO_FAST_CHECK=1 &
one mtg.pg s4_g531_chk $S/m531.json 4 413 $Z MTG_ORACLE_BP_RETAIN_CHECK=1 MTG_ORACLE_PARETO_FAST_CHECK=1 MTG_MANA_ORACLE_DECISION_S=150 &
wait
echo done > $S/stage4.DONE
