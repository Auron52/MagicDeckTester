#!/bin/bash
# units (worktree data), then goldfish identity (base vs bin1, 12 jobs) and the 76-job ident set on bin1, under BOX.lock
S=/workspaces/MagicDeckTester/build/scratch/duel/s11
W=/workspaces/MagicDeckTester/.claude/worktrees/duel
L=/workspaces/MagicDeckTester/build/scratch/control-mode/BOX.lock
flock $L $S/units.sh
for arm in base new; do
  if [ $arm = base ]; then BIN=/workspaces/MagicDeckTester/build/scratch/duel/s10/base/mtg; M=$S/ident/gf.json; else BIN=$S/bin1/mtg; M=/workspaces/MagicDeckTester/build/scratch/duel/s9/ident/manifest.json; fi
  O=$S/ident/$arm; mkdir -p $O
  MTG_RSS_CAP_GB=34 flock $L env -C "$W" "$BIN" --batch "$M" --threads "$(nproc)" --cards-json "$W/src/cards/data/cards.json" --game-log-dir "$O" > "$O/batch.out" 2> "$O/batch.err"
  echo "rc=$?" > $O/DONE
done
touch $S/GATES.DONE
