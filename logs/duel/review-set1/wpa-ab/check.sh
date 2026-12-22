#!/bin/bash
# Lane job (2 slots): (1) parse every job of the full A/B manifest, every game skipped; (2) the 1-deal side-B arming
# control on burn e029: CTLDEF must give digest b9013f1733edd3af and CTLM0 d8e9bbe28aba9792 (wpa2 repros).
R=/workspaces/MagicDeckTester; W=$R/.claude/worktrees/rs1-wpa; D=$R/build/scratch/duel/review-set1/wpa/ab
BIN=$R/build/scratch/duel/review-set1/wpa/mtg.wpa2
. $D/envunset.sh
mkdir -p $D/chk/trace $D/chk/logs
env $UNSET env -C $W MTG_PGO=0 $BIN --batch $D/manifest_parse.json --threads 2 --cards-json $W/src/cards/data/cards.json \
  --game-log-dir $D/chk/logs_parse > $D/chk/parse.out 2> $D/chk/parse.err
echo "parse rc=$?" > $D/chk/rc
env $UNSET env -C $W MTG_PGO=0 $BIN --batch $D/manifest_ctl.json --threads 2 --cards-json $W/src/cards/data/cards.json \
  --game-log-dir $D/chk/logs --game-trace-dir $D/chk/trace > $D/chk/ctl.out 2> $D/chk/ctl.err
echo "ctl rc=$?" >> $D/chk/rc
touch $D/chk/DONE
