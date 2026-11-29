#!/bin/bash
# stage3: single-decision A/B of the three cuts on g5 T5 m1, check modes, then the 20-game Blood Sun set and the
# Dragonstorm / Prevent Damage set on the new binary. Runs in a 2-slot lane job: two 1-thread runs at a time.
S=/workspaces/MagicDeckTester/build/scratch/bs-oracle
B=$S/mtg.dcen
cd /workspaces/MagicDeckTester/.claude/worktrees/bs-oracle
one() { # one <tag> <manifest> <turn> <menu> [ENV=VAL...]
  local T=$1 M=$2 TU=$3 ME=$4; shift 4
  env "$@" MTG_PGO=0 MTG_MANA_ORACLE=2 MTG_MANA_ORACLE_ONLY_TURN=$TU MTG_MANA_ORACLE_ONLY_MENU=$ME MTG_MANA_ORACLE_HEAVY=1 \
    $B --batch $M --threads 1 > $S/$T.out 2> >(grep -E "DECISION-COST|^=== MANA ORACLE|MISMATCH|^\[pay-probes\]|bp-enum\]" > $S/$T.err)
}
OFF="MTG_ORACLE_BP_RETAIN=0 MTG_ORACLE_PARETO_FAST=0 MTG_ORACLE_BACKSTOP_UNITS=0"
one s3_g5_all $S/m5.json 5 32 &
one s3_g5_off $S/m5.json 5 32 $OFF &
wait
one s3_g5_fast $S/m5.json 5 32 MTG_ORACLE_BP_RETAIN=0 MTG_ORACLE_BACKSTOP_UNITS=0 &
one s3_g5_ret $S/m5.json 5 32 MTG_ORACLE_PARETO_FAST=0 MTG_ORACLE_BACKSTOP_UNITS=0 &
wait
one s3_g5_chk $S/m5.json 5 32 MTG_ORACLE_BP_RETAIN_CHECK=1 MTG_ORACLE_PARETO_FAST_CHECK=1 &
one s3_g531_chk $S/m531.json 4 413 MTG_ORACLE_BP_RETAIN_CHECK=1 MTG_ORACLE_PARETO_FAST_CHECK=1 MTG_MANA_ORACLE_DECISION_S=150 &
wait
one s3_g51_chk $S/m51.json 4 186 MTG_ORACLE_BP_RETAIN_CHECK=1 MTG_ORACLE_PARETO_FAST_CHECK=1 MTG_MANA_ORACLE_DECISION_S=150 &
one s3_g51_tr $S/m51.json 4 186 MTG_ORACLE_PAY_PROBES_TRACE=1 MTG_MANA_ORACLE_DECISION_S=60 MTG_ORACLE_BACKSTOP_UNITS=0 &
wait
echo singles > $S/stage3a.DONE
bash $S/arm.sh $B 2 $S/mbs20.json dc_bs
bash $S/arm.sh $B 2 $S/mother.json dc_other
echo done > $S/stage3.DONE
