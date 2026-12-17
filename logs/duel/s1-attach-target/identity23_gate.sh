#!/usr/bin/env bash
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_attach_target_ci_fix_wt
O=$R/build/scratch/duel/s1_attach_target_validation/id
P=$R/build/scratch/duel/s1_attach_target_ci_fix_fast_gate
M=$R/build/scratch/duel/s0/m/id.json
CARDS=$R/src/cards/data/cards.json
SRC=775e11b4660ee339f8a265f726a427e56879dc18
mkdir -p "$O/candidate"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = 0f462937a8e28b8dc74a7d9381a71ada6212ca7e ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = 1fe9c7fb2846f32e55a043d3cf96ca7df89f00c4 ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test)" ] &&
    [ "$(sha256sum "$M" | cut -d' ' -f1)" = 1ee1a53cea0895f8ef37761c855e778ac6143696a3524871c9e305a545ca3139 ] &&
    [ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ]
}
check || fail 'source or identity fixture changed'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'final fast source gate stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'final fast source gate failed'
check || fail 'source or identity fixture changed after build'
python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" "$W/build/Release/mtg" "$SRC" \
    > "$O/candidate.version" 2>&1 || fail 'candidate binary provenance failed'
bash "$R/scripts/box_lane.sh" --slots 2 --cap-gb 6 -- \
    env -C "$R" MTG_PGO=0 "$W/build/Release/mtg" --batch "$M" --threads 2 \
    --cards-json "$CARDS" --game-log-dir "$O/candidate" --resume \
    > "$O/candidate/batch.out" 2> "$O/candidate/batch.err"
rc=$?; printf 'rc=%s\n' "$rc" > "$O/candidate/DONE"
[ "$rc" -eq 0 ] || fail 'candidate identity batch failed'
python3 "$R/logs/duel/s1-attach-target/verify_identity23.py" > "$O/result.txt" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/verify.DONE"
[ "$rc" -eq 0 ] || fail 'identity comparison failed'
check || fail 'source changed after identity'
printf 'rc=0\n' > "$O/ALL.DONE"
