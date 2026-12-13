#!/bin/bash
S=/workspaces/MagicDeckTester/build/scratch/claude-cg-orchard
W=/workspaces/MagicDeckTester/.claude/worktrees/cg-chain
L=$S/build-old.log
while ! grep -q '^EXIT' $L; do sleep 20; done
grep -q '^EXIT 0' $L || { echo "OLD build failed" >> $S/BUILD_STATUS; exit 1; }
mkdir -p $S/arms/OLD
cp $W/build/Release/mtg $S/arms/OLD/ && cp $W/src/cards/data/cards.json $S/arms/OLD/ && echo 25c36677a > $S/arms/OLD/COMMIT
echo "OLD=25c36677a copied" >> $S/BUILD_STATUS
exec $S/tools/build_arms.sh MAIN=b1fec9f78 NOENTRY=38e325b11 TAPONLY=151bf2c90 BANK=cf4d92c2f LASTPRI=c41fc33be C7fee=7fee7a674 C186=186d9c613 C5f8=5f8c3b18e Cfed=fed9d3f40 Cc32=c3250e83d FINAL=fa578a6cb
