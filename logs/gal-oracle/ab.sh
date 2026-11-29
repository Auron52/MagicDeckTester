#!/bin/bash
# The 60-game measurement, one arm after another in one 2-slot lane job: <bin> <tag-prefix>
S=/workspaces/MagicDeckTester/build/scratch/gal-oracle
B=$1; T=$2
$S/arm.sh ${T}_on  $B $S/m60.json 2
$S/arm.sh ${T}_nooracle $B $S/m60.json 2 MTG_MANA_ORACLE=0
$S/arm.sh ${T}_off $B $S/m60.json 2 MTG_ORACLE_FED_ZERO_FOLD=0 MTG_ORACLE_PURE_FACE_FOLD=0 MTG_ORACLE_TAP_GOAL_FOLD=0
echo done > $S/${T}.ab.DONE
