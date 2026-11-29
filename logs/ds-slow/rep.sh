#!/bin/bash
# usage: rep.sh <bin> <tag> [extra env...]
cd /workspaces/MagicDeckTester
S=build/scratch/ds-slow
b=$1; t=$2; shift 2
env "$@" perf stat -e instructions:u -x, -o $S/$t.perf $b decks/Dragonstorm/Dragonstorm.cod --profile decks/Dragonstorm/Dragonstorm.profile.json --seed 5410011 --game-index 11 --games 1 > $S/$t.out 2> $S/$t.err
echo $? > $S/$t.DONE
