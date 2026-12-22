#!/bin/bash
# Lane job (2 slots), 2026-12-22 after the Midrange Burn swap: (1) parse every job of the new A/B manifest, every game
# skipped; (2) ONE Midrange Burn deal (DEF__mburn__00's deal; the deck's first duel) must finish without aborting.
R=/workspaces/MagicDeckTester; W=$R/.claude/worktrees/rs1-wpa; D=$R/build/scratch/duel/review-set1/wpa/ab
BIN=$R/build/scratch/duel/review-set1/wpa/mtg.wpa2
. $D/envunset.sh
mkdir -p $D/chk2/trace $D/chk2/logs
env $UNSET env -C $W MTG_PGO=0 $BIN --batch $D/manifest_parse.json --threads 2 --cards-json $W/src/cards/data/cards.json \
  --game-log-dir $D/chk2/logs_parse > $D/chk2/parse.out 2> $D/chk2/parse.err
echo "parse rc=$?" > $D/chk2/rc
env $UNSET env -C $W MTG_PGO=0 $BIN --batch $D/manifest_mburn1.json --threads 2 --cards-json $W/src/cards/data/cards.json \
  --game-log-dir $D/chk2/logs --game-trace-dir $D/chk2/trace > $D/chk2/mburn.out 2> $D/chk2/mburn.err
echo "mburn rc=$?" >> $D/chk2/rc
touch $D/chk2/DONE
