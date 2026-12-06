#!/bin/bash
# trace1.sh <blk> <gi> <tag> [ENV=..]: one game at d8 b0 with a --log-dir trace (blk elstd/elhg/wwstd/wwhg; AB2 seeds).
W=/workspaces/MagicDeckTester/.claude/worktrees/elves-castorder; S=/workspaces/MagicDeckTester/build/scratch/castorder/tr
blk=$1; gi=$2; tag=$3; shift 3
case $blk in el*) D="decks/Elves/Elves.cod"; P="decks/Elves/Elves.profile.json";; *) D="decks/Wellwisher Elves/Wellwisher Elves.cod"; P="decks/Wellwisher Elves/Wellwisher Elves.profile.json";; esac
case $blk in *hg) SEED=$((${HGB:-9442001}+gi)); X=""; export MTG_START_LIFE=30 MTG_OPPONENT_HEADS=2;; *) SEED=$((${SDB:-9441001}+gi)); X="";; esac
mkdir -p $S/$tag.$blk$gi; cd $W
env MTG_RSS_CAP_GB=16 "$@" build/Release/mtg "$D" --profile "$P" --games 1 --seed $SEED --game-index $gi --depth 8 --budget-ms 0 --ignore-play-profile $X --log-dir $S/$tag.$blk$gi > $S/$tag.$blk$gi.out 2>&1
ls $S/$tag.$blk$gi/*.json | head -1
