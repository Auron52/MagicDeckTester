#!/bin/bash
D=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/replace-gap
bash $D/b1/run.sh
bash $D/b2/run.sh
echo done > $D/CHAIN_DONE
