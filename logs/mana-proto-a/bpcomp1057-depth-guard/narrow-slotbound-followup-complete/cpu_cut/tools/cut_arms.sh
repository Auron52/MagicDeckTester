#!/bin/bash
S=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/cpu-cut
B=/workspaces/MagicDeckTester/build/wt/mana-proto-a-cpu-cut/Release/mtg
tag=${1:-cut1}
bash $S/tools/run_stat.sh $B subA sidecar $S/$tag-subA-sidecar
bash $S/tools/run_stat.sh $B subA original $S/$tag-subA-original
touch $S/${tag}_DONE
