#!/bin/bash
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-inner
for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
source /workspaces/MagicDeckTester/build/scratch/mana-proto-a/ladder-1219/env.sh
/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/mtg.inner8 --batch /workspaces/MagicDeckTester/build/scratch/mana-proto-a/d8b0-offcheck/manifest.json --threads 2 --game-log-dir /workspaces/MagicDeckTester/build/scratch/mana-proto-a/d8b0-offcheck/wins > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/d8b0-offcheck/batch.out 2> /workspaces/MagicDeckTester/build/scratch/mana-proto-a/d8b0-offcheck/batch.err
echo rc=$? > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/d8b0-offcheck/DONE
