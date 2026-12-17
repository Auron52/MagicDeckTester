#!/usr/bin/env bash
# Candidate batch traces prove actual Guide/Ulamog attack trigger coverage.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_guide_priority_wt
O=$R/build/scratch/duel/s1_guide_priority_validation/attack_probe
P=$R/build/scratch/duel/s1_guide_priority_gate
M=$R/logs/duel/s1-guide-priority/attack_probe_manifest.json
VERIFY=$R/logs/duel/s1-priority-route/verify_trigger_coverage.py
CARDS=$R/src/cards/data/cards.json
PIN=221f98cf1986daec543b52a10740bad3b0bff9e5
SRC=ac3c71baf2e1aff9e3621b222e14e702c08a4f61
TEST=aea83a7fb4f6f834985e422009f83b2ee7c6f483
DECKS=01c14fa5b923876d36c5adeef740382b6292e47d
mkdir -p "$O/trace"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = "$PIN" ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = "$TEST" ] &&
    [ "$(git -C "$W" rev-parse HEAD:decks)" = "$DECKS" ] &&
    [ "$(git -C "$R" rev-parse HEAD:decks)" = "$DECKS" ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test decks)" ] &&
    [ -z "$(git -C "$R" status --porcelain -- decks)" ] &&
    [ "$(sha256sum "$M" | cut -d' ' -f1)" = c96ebf7ef0cdea6510e8e8e8000465dd03176955972d687b778d6a0df812d096 ] &&
    [ "$(sha256sum "$VERIFY" | cut -d' ' -f1)" = 314e72bda38d8d1b65cf35c9f044e2eda102e47940f1b3ea33a8d52870dfe219 ] &&
    [ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ]
}
[ ! -e "$O/ALL.DONE" ] && [ ! -e "$O/STOPPED" ] || fail 'attack probe already terminal'
check || fail 'source or attack fixture changed'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'Guide Linux gate stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'Guide Linux gate failed'
check || fail 'source or attack fixture changed after build'
python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" "$W/build/Release/mtg" "$SRC" \
    > "$O/binary.version" 2>&1 || fail 'binary provenance failed'
bash "$R/scripts/box_lane.sh" --slots 2 --cap-gb 6 -- \
    env -C "$R" MTG_PGO=0 "$W/build/Release/mtg" --batch "$M" --threads 2 \
    --cards-json "$CARDS" --game-log-dir "$O" --game-trace-dir "$O/trace" --resume \
    > "$O/batch.out" 2> "$O/batch.err"
rc=$?; printf 'rc=%s\n' "$rc" > "$O/batch.DONE"
[ "$rc" -eq 0 ] || fail 'attack probe batch failed'
python3 "$VERIFY" "$O" "$M" > "$O/result.txt" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/verify.DONE"
[ "$rc" -eq 0 ] || fail 'candidate attack triggers not covered'
check || fail 'source or attack fixture changed after batch'
printf 'rc=0\n' > "$O/ALL.DONE"
