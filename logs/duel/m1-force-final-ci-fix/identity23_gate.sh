#!/usr/bin/env bash
# Goldfish/control identity for combined Force plus final-capture S1.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/m1_force_final_ci_fix_wt
O=$R/build/scratch/duel/m1_force_final_ci_fix_identity
P=$R/build/scratch/duel/m1_force_final_ci_fix_early_gate
B=$R/build/scratch/duel/s1_attach_target_validation/id
M=$R/build/scratch/duel/s0/m/id.json
CARDS=$R/src/cards/data/cards.json
PIN=dc1d0a4e3d9f9f56bbef86521977a1d10eb8f74b
SRC=763692c86f1461b9bf825a0a5c2ebe3bf7760f87
TEST=503e9d85534b148a811fd105d21fe35011e220d5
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
[ ! -e "$O/ALL.DONE" ] && [ ! -e "$O/STOPPED" ] || fail 'combined Force identity gate already terminal'
check || fail 'combined Force source or identity fixture changed'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'combined Force Linux gate stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'combined Force Linux gate failed'
[ "$(cat "$B/ALL.DONE" 2>/dev/null)" = rc=0 ] || fail 'final-capture identity baseline failed'
check || fail 'combined Force source or identity fixture changed after build'
python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" "$W/build/Release/mtg" "$SRC" \
    > "$O/candidate.version" 2>&1 || fail 'combined Force binary provenance failed'
bash "$R/scripts/box_lane.sh" --slots 2 --cap-gb 6 -- \
    env -C "$R" MTG_PGO=0 "$W/build/Release/mtg" --batch "$M" --threads 2 \
    --cards-json "$CARDS" --game-log-dir "$O/candidate" --resume \
    > "$O/candidate/batch.out" 2> "$O/candidate/batch.err"
rc=$?; printf 'rc=%s\n' "$rc" > "$O/candidate/DONE"
[ "$rc" -eq 0 ] || fail 'combined Force identity batch failed'
python3 "$R/logs/duel/s1-priority-identity/verify23.py" "$B/candidate" "$O/candidate" \
    > "$O/result.txt" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/verify.DONE"
[ "$rc" -eq 0 ] || fail 'combined Force identity comparison failed'
check || fail 'combined Force source changed after identity'
printf 'rc=0\n' > "$O/ALL.DONE"
