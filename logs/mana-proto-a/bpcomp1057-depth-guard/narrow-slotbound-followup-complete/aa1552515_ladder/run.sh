#!/bin/bash
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-payfix
for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
source /workspaces/MagicDeckTester/build/scratch/mana-proto-a/aa-1552515-ladder/env.sh
export MTG_RSS_CAP_GB=24
mkdir -p /workspaces/MagicDeckTester/build/scratch/mana-proto-a/aa-1552515-ladder/wins
/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/mtg.inner10 --batch /workspaces/MagicDeckTester/build/scratch/mana-proto-a/aa-1552515-ladder/manifest.json --threads 16 --game-log-dir /workspaces/MagicDeckTester/build/scratch/mana-proto-a/aa-1552515-ladder/wins > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/aa-1552515-ladder/batch.out 2> /workspaces/MagicDeckTester/build/scratch/mana-proto-a/aa-1552515-ladder/batch.err
echo rc=$? > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/aa-1552515-ladder/DONE
