#!/usr/bin/env bash
# A matrix game abandoned in one arm is excluded from every arm before its serial copies run.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"
BIN=${1:-build/Release/mtg}
OUT=${2:-build/scratch/batch_shared_abandon_check}
mkdir -p "$OUT"

python3 - "$OUT/manifest.json" <<'PY'
import json, sys
deck = "decks/Gods/Gods.cod"
profile = "decks/Gods/Gods.profile.json"
jobs = []
for name, weight, ceiling, share in (
    ("first", 300, 1, True),
    ("shared", 200, 0, True),
    ("independent", 100, 0, False),
):
    jobs.append({"name": name, "deck": deck, "profile": profile, "games": 1,
                 "seed": 5030, "game_index": 30, "depth": 3, "budget_ms": 10,
                 "ignore_play_profile": True, "cell": name, "weight": weight,
                 "abandon_units": ceiling, "same_seed_inflight": 1,
                 "skip_same_seed_on_abandon": share})
json.dump({"jobs": jobs}, open(sys.argv[1], "w"))
PY

"$BIN" --batch "$OUT/manifest.json" --threads 3 \
    --game-log-dir "$OUT" --resume > "$OUT/out" 2> "$OUT/err"
test "$(cat "$OUT/first.abandoned")" = 30
test "$(cat "$OUT/shared.abandoned")" = 30
test "$(wc -l < "$OUT/independent.wins")" -eq 1
test "$(rg -c 'shared-abandon job=shared gi=30' "$OUT/err")" -eq 1
echo "shared abandonment: passed (sibling skipped, independent job played)"
