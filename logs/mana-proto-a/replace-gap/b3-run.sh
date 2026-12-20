#!/bin/bash
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-payfix
for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
source /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s-later-inner10/env.sh
export MTG_RSS_CAP_GB=12
export MTG_MANA_SOLVER_PLAY_STATS=1
export MTG_MANA_SHADOW=resource
export MTG_MANA_SHADOW_SAMPLE=4
B=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/replace-gap/b3
/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/mtg.inner10 --batch $B/manifest.json --threads 2 --game-log-dir $B/wins > $B/batch.out 2> $B/batch.err
echo rc=$? > $B/DONE
