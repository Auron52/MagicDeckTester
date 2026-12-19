#!/bin/bash
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-payfix
for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
source /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s-later-inner10/env.sh
export MTG_RSS_CAP_GB=10
mkdir -p /workspaces/MagicDeckTester/build/scratch/mana-proto-a/aa-1541948-d8b0/wins-d8b0
/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/mtg.inner10 --batch /workspaces/MagicDeckTester/build/scratch/mana-proto-a/aa-1541948-d8b0/d8b0.json --threads 1 --game-log-dir /workspaces/MagicDeckTester/build/scratch/mana-proto-a/aa-1541948-d8b0/wins-d8b0 > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/aa-1541948-d8b0/d8b0.out 2> /workspaces/MagicDeckTester/build/scratch/mana-proto-a/aa-1541948-d8b0/d8b0.err
echo rc=$? > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/aa-1541948-d8b0/d8b0.DONE
