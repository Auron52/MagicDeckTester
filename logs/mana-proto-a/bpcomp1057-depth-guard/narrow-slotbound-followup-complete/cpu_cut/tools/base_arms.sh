#!/bin/bash
S=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/cpu-cut
B=/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-sidecar-slim/build/Release/mtg
bash $S/tools/run_stat.sh $B subA sidecar $S/base-subA-sidecar
bash $S/tools/run_stat.sh $B subA original $S/base-subA-original
touch $S/BASE_DONE
