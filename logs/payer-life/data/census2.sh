#!/bin/bash
# Life-release census, final binary (mtg.new5): census1227 corpus, seed 7310001; light 40 games at nproc threads,
# heavy 20 games at 20 threads under MTG_RSS_CAP_GB=36 (the base census's own setting: 32 threads aborted on the
# per-process RSS cap in the first attempt -- a memory exception, recorded).
cd /workspaces/MagicDeckTester/.claude/worktrees/payer-life
S=/workspaces/MagicDeckTester/build/scratch/payer-life
export MTG_PGO=0 MTG_LINE_PAYER_LIFE_STATS=1
exec 9>/workspaces/MagicDeckTester/build/scratch/line-payer/bigrun.lock; flock 9
date -u +START=%T > $S/census2.status
T=$(nproc)
MTG_RSS_CAP_GB=30 python3 scripts/mana_oracle.py 1_drop_burn cmc_burn creature_giving gods keep_mana selesnya_lifegain treasure_hunt --games 40 --seed 7310001 --threads $T --name payerlife2-light --no-identity --bin $S/mtg.new5 > $S/census2-light.log 2>&1; echo "light rc=$?" >> $S/census2.status
MTG_RSS_CAP_GB=36 python3 scripts/mana_oracle.py blood_sun coin_flip eldrazi_displacer_flicker fungus landfall_elementals maze_s_end melira_pod midrange_burn --games 20 --seed 7310001 --threads 20 --name payerlife2-heavy --no-identity --bin $S/mtg.new5 > $S/census2-heavy.log 2>&1; echo "heavy rc=$?" >> $S/census2.status
date -u +END=%T >> $S/census2.status
touch $S/census2.DONE
