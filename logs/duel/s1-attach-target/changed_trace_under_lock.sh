#!/usr/bin/env bash
set -u
R=/workspaces/MagicDeckTester
O=$R/build/scratch/duel/s1_attach_target_validation
T=$O/changed_trace
CARDS=$R/build/scratch/duel/tpland2/cards_wt.json
printf '%s\n' "$(nproc)" > "$T/workers.txt"
for arm in base candidate; do
    d=$T/$arm
    mkdir -p "$d/trace"
    env -C "$R" MTG_PGO=0 MTG_RSS_CAP_GB=24 "$O/$arm.mtg" \
        --batch "$T/manifest.json" --threads "$(cat "$T/workers.txt")" --cards-json "$CARDS" \
        --game-log-dir "$d" --game-trace-dir "$d/trace" --resume \
        > "$d/batch.out" 2> "$d/batch.err"
    rc=$?; printf 'rc=%s\n' "$rc" > "$d/DONE"
    [ "$rc" -eq 0 ] || exit "$rc"
done
