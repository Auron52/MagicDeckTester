#!/usr/bin/env bash
set -u
R=/workspaces/MagicDeckTester
O=$R/build/scratch/duel/k16_extension
P=$R/build/scratch/duel/k16_independent
BIN=$P/mtg.run
CARDS=$R/build/scratch/duel/tpland2/cards_wt.json
fail() { printf '%s\n' "$1" > "$O/under_lock.STOPPED"; exit 1; }
python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" "$BIN" a4d396ce72a28a1f0b6eaa08ffa944defe6ba238 \
    > "$O/binary.version" 2>&1 || fail 'binary provenance failed'
env -C "$R" MTG_PGO=0 MTG_RSS_CAP_GB=24 "$BIN" \
    --batch "$O/manifest.json" --threads "$(cat "$O/workers.txt")" --cards-json "$CARDS" \
    --game-log-dir "$O/logs" > "$O/batch.out" 2> "$O/batch.err"
rc=$?; printf 'rc=%s\n' "$rc" > "$O/batch.DONE"
[ "$rc" -eq 0 ] || fail 'pooled batch failed'
python3 "$O/report.py" > "$O/report.txt" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/report.DONE"
[ "$rc" -eq 0 ] || fail 'strict report failed'
