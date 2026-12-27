#!/bin/bash
# Final binary (memo + realised-pain trigger + third held pass): census on the decks pass 2 targets.
cd /workspaces/MagicDeckTester/.claude/worktrees/payer-life
S=/workspaces/MagicDeckTester/build/scratch/payer-life2
export MTG_PGO=0
exec 9>/workspaces/MagicDeckTester/build/scratch/line-payer/bigrun.lock; flock 9
date -u +START=%T > $S/run7.status; free -g >> $S/run7.status
MTG_RSS_CAP_GB=30 python3 scripts/mana_oracle.py selesnya_lifegain --games 40 --seed 7310001 --threads $(nproc) --name payerlife4-light --no-identity --bin $S/mtg.memo2 > $S/run7-light.log 2>&1; echo "light rc=$?" >> $S/run7.status
MTG_RSS_CAP_GB=36 python3 scripts/mana_oracle.py eldrazi_displacer_flicker fungus landfall_elementals melira_pod --games 20 --seed 7310001 --threads 20 --name payerlife4-heavy --no-identity --bin $S/mtg.memo2 > $S/run7-heavy.log 2>&1; echo "heavy rc=$?" >> $S/run7.status
date -u +END=%T >> $S/run7.status
touch $S/run7.DONE
