#!/bin/bash
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-payfix
for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
source /workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna-1544959/env.sh
export MTG_RSS_CAP_GB=10
mkdir -p /workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna-1544959/wins-ladder
/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/mtg.inner10 --batch /workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna-1544959/ladder.json --threads 1 --game-log-dir /workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna-1544959/wins-ladder > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna-1544959/ladder.out 2> /workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna-1544959/ladder.err
echo rc=$? > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna-1544959/ladder.DONE
