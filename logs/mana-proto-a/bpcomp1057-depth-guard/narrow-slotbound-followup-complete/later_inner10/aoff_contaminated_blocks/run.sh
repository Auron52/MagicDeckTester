#!/bin/bash
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-payfix
for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
source /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s-later-aoff-inner10/env.sh
export MTG_RSS_CAP_GB=10
/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/mtg.inner10 --batch /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s-later-aoff-inner10/manifest.json --threads 2 --game-log-dir /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s-later-aoff-inner10/wins > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s-later-aoff-inner10/batch.out 2> /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s-later-aoff-inner10/batch.err
echo rc=$? > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s-later-aoff-inner10/DONE
