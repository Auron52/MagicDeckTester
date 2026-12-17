#!/usr/bin/env bash
# Ten paired K8 Force fixtures through in-process and split duel routes.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/m1_force_final_ci_fix_wt
O=$R/build/scratch/duel/m1_force_final_ci_fix_parity
P=$R/build/scratch/duel/m1_force_final_ci_fix_identity
M=$O/manifest.json
FIXTURE=$R/logs/duel/m1-force-final-ci-fix/parity20_manifest.json
CARDS=$R/src/cards/data/cards.json
VERIFY=$R/logs/duel/m1-force-final-ci-fix/verify_parity20.py
PIN=dc1d0a4e3d9f9f56bbef86521977a1d10eb8f74b
SRC=763692c86f1461b9bf825a0a5c2ebe3bf7760f87
TEST=503e9d85534b148a811fd105d21fe35011e220d5
DECKS=01c14fa5b923876d36c5adeef740382b6292e47d
unset MTG_DUEL_CENSUS MTG_DUEL_NC_K MTG_DUEL_NC MTG_DUEL_AGREE MTG_DUEL_VIEWER_PROC
mkdir -p "$O"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = "$PIN" ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = "$TEST" ] &&
    [ "$(git -C "$W" rev-parse HEAD:decks)" = "$DECKS" ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test decks)" ] &&
    [ "$(git -C "$R" rev-parse HEAD:decks)" = "$DECKS" ] &&
    [ -z "$(git -C "$R" status --porcelain -- decks)" ] &&
    [ "$(sha256sum "$FIXTURE" | cut -d' ' -f1)" = ea99a2e3f11d4e0d4c587e1e55140d857de2c4e519872bd44ea2caba5409b528 ] &&
    [ "$(sha256sum "$M" | cut -d' ' -f1)" = ea99a2e3f11d4e0d4c587e1e55140d857de2c4e519872bd44ea2caba5409b528 ] &&
    [ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ] &&
    [ "$(sha256sum "$VERIFY" | cut -d' ' -f1)" = df0ee861d6a0a623eefb7f1da465e548dee7138afe2450f117f0600b0dd15c15 ]
}
[ ! -e "$O/ALL.DONE" ] && [ ! -e "$O/STOPPED" ] || fail 'combined Force parity gate already terminal'
[ -e "$M" ] || cp "$FIXTURE" "$M" || fail 'cannot stage parity manifest'
check || fail 'combined Force source or parity fixture changed'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'combined Force identity gate stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'combined Force identity gate failed'
check || fail 'combined Force source or parity fixture changed after identity'
python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" "$W/build/Release/mtg" "$SRC" \
    > "$O/binary.version" 2>&1 || fail 'combined Force binary provenance failed'
bash "$R/scripts/box_lane.sh" --slots 2 --cap-gb 6 -- \
    env -C "$R" MTG_PGO=0 "$W/build/Release/mtg" --batch "$M" --threads 2 \
    --cards-json "$CARDS" --game-log-dir "$O" --resume \
    > "$O/batch.out" 2> "$O/batch.err"
rc=$?; printf 'rc=%s\n' "$rc" > "$O/batch.DONE"
[ "$rc" -eq 0 ] || fail 'combined Force parity batch failed'
python3 "$VERIFY" "$O" > "$O/result.txt" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/verify.DONE"
[ "$rc" -eq 0 ] || fail 'combined Force parity verification failed'
check || fail 'combined Force source or parity fixture changed after batch'
printf 'rc=0\n' > "$O/ALL.DONE"
