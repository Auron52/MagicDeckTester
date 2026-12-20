#!/bin/bash
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-payfix
for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
source /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s-later-inner10/env.sh
export MTG_RSS_CAP_GB=12
export MTG_MANA_SOLVER_PLAY_STATS=1
export MTG_MANA_SOLVER_PLAY_AUDIT=1
export MTG_MANA_SOLVER_PLAY_AUDIT_TRACE=1000000
export MTG_PAY_SITE_STATS=1
export MTG_MANA_SHADOW=resource
export MTG_MANA_SHADOW_SAMPLE=256
/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/mtg.inner10 --batch /workspaces/MagicDeckTester/build/scratch/mana-proto-a/replace-gap/b2/manifest.json --threads 2 --game-log-dir /workspaces/MagicDeckTester/build/scratch/mana-proto-a/replace-gap/b2/wins > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/replace-gap/b2/batch.out 2> /workspaces/MagicDeckTester/build/scratch/mana-proto-a/replace-gap/b2/batch.err
echo rc=$? > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/replace-gap/b2/DONE
