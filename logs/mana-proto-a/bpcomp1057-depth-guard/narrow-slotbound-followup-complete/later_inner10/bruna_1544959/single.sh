#!/bin/bash
cd /workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-payfix
for v in $(env | grep -o '^MTG_[A-Z0-9_]*'); do unset $v; done
source /workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna-1544959/env.sh
export MTG_RSS_CAP_GB=8
B=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner/mtg.inner10
mkdir -p /workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna-1544959/logO /workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna-1544959/logA
MTG_MANA_SOLVER_PLAY=0 MTG_MANA_SOLVER_AUGMENT_EXT=0 $B decks/Bruna/Bruna.cod --profile decks/Bruna/Bruna.profile.json --seed 1544959 --game-index 1544959 --games 1 --max-turns 8 --log-dir /workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna-1544959/logO > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna-1544959/logO/out.txt 2>&1
MTG_MANA_SOLVER_PLAY=0 MTG_MANA_SOLVER_AUGMENT=1 MTG_MANA_SOLVER_AUGMENT_EXT=0 MTG_MANA_PLAN_CERT=1 MTG_MANA_IDEAL_ORDER=1 MTG_MANA_NATIVE_TAIL=1 MTG_AUGMENT_NONBINDING_BOUND=1 MTG_AUGMENT_NO_PLAN_PRICE=1 MTG_AUGMENT_LAZY_CAND_RESET=1 $B decks/Bruna/Bruna.cod --profile decks/Bruna/Bruna.profile.json --seed 1544959 --game-index 1544959 --games 1 --max-turns 8 --log-dir /workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna-1544959/logA > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna-1544959/logA/out.txt 2>&1
echo done > /workspaces/MagicDeckTester/build/scratch/mana-proto-a/bruna-1544959/single.DONE
