#!/bin/bash
# Final binary (mtg.new6, pain floor): census on the decks the release moves, then the paired A/B on them.
cd /workspaces/MagicDeckTester/.claude/worktrees/payer-life
S=/workspaces/MagicDeckTester/build/scratch/payer-life
export MTG_PGO=0
exec 9>/workspaces/MagicDeckTester/build/scratch/line-payer/bigrun.lock; flock 9
date -u +START=%T > $S/run6.status
MTG_RSS_CAP_GB=30 python3 scripts/mana_oracle.py selesnya_lifegain --games 40 --seed 7310001 --threads $(nproc) --name payerlife3-light --no-identity --bin $S/mtg.new6 > $S/run6-light.log 2>&1; echo "light rc=$?" >> $S/run6.status
MTG_RSS_CAP_GB=36 python3 scripts/mana_oracle.py eldrazi_displacer_flicker fungus landfall_elementals melira_pod --games 20 --seed 7310001 --threads 20 --name payerlife3-heavy --no-identity --bin $S/mtg.new6 > $S/run6-heavy.log 2>&1; echo "heavy rc=$?" >> $S/run6.status
MTG_DUMP_WINS=1 MTG_RSS_CAP_GB=30 $S/mtg.new6 --batch $S/ab6.json --threads $(nproc) > $S/ab6.out 2> $S/ab6.err; echo "ab rc=$?" >> $S/run6.status
date -u +END=%T >> $S/run6.status
touch $S/run6.DONE
