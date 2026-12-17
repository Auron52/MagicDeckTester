#!/usr/bin/env bash
# Hook-null identity for corrected Jorn timing, against the Guide child.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_jorn_priority_wt
O=$R/build/scratch/duel/s1_jorn_timing_validation/id
P=$R/build/scratch/duel/s1_jorn_timing_gate
B=$R/build/scratch/duel/s1_guide_priority_validation/id
M=$R/build/scratch/duel/s0/m/id.json
CARDS=$R/src/cards/data/cards.json
PIN=19d19513fe869ab0031858c2396439fe2bbb0acf
SRC=38b9aba67eed50934b0c0f683b1d773baab3e43e
TEST=93c310d277a5b6ea905d8a97a71452d2ccdba16f
mkdir -p "$O/candidate"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = "$PIN" ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = "$TEST" ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test)" ] &&
    [ "$(sha256sum "$M" | cut -d' ' -f1)" = 1ee1a53cea0895f8ef37761c855e778ac6143696a3524871c9e305a545ca3139 ] &&
    [ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ] &&
    [ "$(sha256sum "$R/logs/duel/s1-priority-identity/verify23.py" | cut -d' ' -f1)" = b6ff079455be039ee35ac4557739633455886308d5fa37fa7dd1a1168ae87443 ]
}
[ ! -e "$O/ALL.DONE" ] && [ ! -e "$O/STOPPED" ] || fail 'Jorn identity gate already terminal'
check || fail 'Jorn source or identity fixture changed'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'Jorn Linux gate stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'Jorn Linux gate failed'
until [ -e "$B/ALL.DONE" ]; do
    [ ! -e "$B/STOPPED" ] || fail 'Guide identity baseline stopped'
    sleep 30
done
[ "$(cat "$B/ALL.DONE")" = rc=0 ] || fail 'Guide identity baseline failed'
check || fail 'source or identity fixture changed after build'
python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" "$W/build/Release/mtg" "$SRC" \
    > "$O/candidate.version" 2>&1 || fail 'Jorn binary provenance failed'
bash "$R/scripts/box_lane.sh" --slots 2 --cap-gb 6 -- \
    env -C "$R" MTG_PGO=0 "$W/build/Release/mtg" --batch "$M" --threads 2 \
    --cards-json "$CARDS" --game-log-dir "$O/candidate" --resume \
    > "$O/candidate/batch.out" 2> "$O/candidate/batch.err"
rc=$?; printf 'rc=%s\n' "$rc" > "$O/candidate/DONE"
[ "$rc" -eq 0 ] || fail 'Jorn identity batch failed'
python3 "$R/logs/duel/s1-priority-identity/verify23.py" "$B/candidate" "$O/candidate" \
    > "$O/result.txt" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/verify.DONE"
[ "$rc" -eq 0 ] || fail 'Jorn identity comparison failed'
check || fail 'source changed after identity'
printf 'rc=0\n' > "$O/ALL.DONE"
