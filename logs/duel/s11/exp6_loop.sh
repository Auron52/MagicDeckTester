#!/bin/bash
# exp6 pooled run loop (eleventh duel agent, 2026-12-05), copied from exp5_loop.sh (cap kept as a safety net).
# The duel binary's RSS grows ~3 GB / 10 min (an accumulation, not one game; run2 reached 35 GB at 1h41m).
# Each iteration runs the pooled batch with --resume under an RSS cap; the cap aborts the process, the
# per-game .partial records keep finished games, and the next iteration replays only the rest.
# DONE only on rc 0. STOPPED after 12 iterations or 2 iterations that add no finished game.
S=/workspaces/MagicDeckTester/build/scratch/duel
O=$S/exp6
BIN=/workspaces/MagicDeckTester/build/frozen/duel/606a03097dc9/mtg
W=/workspaces/MagicDeckTester/.claude/worktrees/duel
CARDS=$O/cards.json
stall=0
for i in 1 2 3 4 5 6 7 8 9 10 11 12; do
  before=$(ls "$O" | grep -c '\.partial$')
  echo "$(date -u +%FT%TZ) iter $i start partial_files=$before" >> "$O/loop.log"
  MTG_RSS_CAP_GB=34 flock /workspaces/MagicDeckTester/build/scratch/control-mode/BOX.lock \
    env -C "$W" "$BIN" --batch "$O/manifest.json" --threads "$(nproc)" --cards-json "$CARDS" \
    --game-log-dir "$O" --resume > "$O/batch.out.iter$i" 2> "$O/batch.err.iter$i"
  rc=$?
  after=$(ls "$O" | grep -c '\.partial$')
  echo "$(date -u +%FT%TZ) iter $i rc=$rc partial_files=$after" >> "$O/loop.log"
  if [ "$rc" -eq 0 ]; then
    cp "$O/batch.out.iter$i" "$O/batch.out"; cp "$O/batch.err.iter$i" "$O/batch.err"
    echo "EXIT 0" >> "$O/batch.out"; touch "$O/DONE"; exit 0
  fi
  if [ "$after" -le "$before" ]; then stall=$((stall+1)); else stall=0; fi
  if [ "$stall" -ge 2 ]; then echo "no progress in 2 iterations (last rc=$rc)" > "$O/STOPPED"; exit 1; fi
done
echo "12 iterations without rc 0" > "$O/STOPPED"; exit 1
