#!/usr/bin/env bash
# Exact-source K8 Anti-Lifegain paired Force comparison, after route parity.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/m1_force_final_ci_fix_wt
C=$R/build/scratch/duel/s1_attach_target_ci_fix_wt
O=$R/build/scratch/duel/m1_force_final_ci_fix_ab
P=$R/build/scratch/duel/m1_force_final_ci_fix_parity
M=$R/logs/duel/m1-force-final-ci-fix/ab60_manifest.json
VERIFY=$R/logs/duel/m1-force-final-ci-fix/compare_ab60.py
CARDS=$R/src/cards/data/cards.json
CSRC=763692c86f1461b9bf825a0a5c2ebe3bf7760f87
BSRC=775e11b4660ee339f8a265f726a427e56879dc18
DECKS=01c14fa5b923876d36c5adeef740382b6292e47d
mkdir -p "$O/candidate" "$O/control"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = dc1d0a4e3d9f9f56bbef86521977a1d10eb8f74b ] &&
    [ "$(git -C "$C" rev-parse HEAD)" = 0f462937a8e28b8dc74a7d9381a71ada6212ca7e ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$CSRC" ] &&
    [ "$(git -C "$C" rev-parse HEAD:src)" = "$BSRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:decks)" = "$DECKS" ] &&
    [ "$(git -C "$C" rev-parse HEAD:decks)" = "$DECKS" ] &&
    [ "$(git -C "$R" rev-parse HEAD:decks)" = "$DECKS" ] &&
    [ -z "$(git -C "$W" status --porcelain -- src decks)" ] &&
    [ -z "$(git -C "$C" status --porcelain -- src decks)" ] &&
    [ -z "$(git -C "$R" status --porcelain -- src decks)" ] &&
    [ "$(sha256sum "$M" | cut -d' ' -f1)" = e9730752d35d46ade6cc9dcf95f243a3aaf8f766ec7cd676fc8b98fe7c840840 ] &&
    [ "$(sha256sum "$O/manifest.json" | cut -d' ' -f1)" = e9730752d35d46ade6cc9dcf95f243a3aaf8f766ec7cd676fc8b98fe7c840840 ] &&
    [ "$(sha256sum "$VERIFY" | cut -d' ' -f1)" = aea3c213d88e6febb2c6baaadf1428f44974f19d599c0b343cbafcea49754fdb ] &&
    [ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ]
}
[ ! -e "$O/ALL.DONE" ] && [ ! -e "$O/STOPPED" ] || fail 'Force A/B gate already terminal'
[ -e "$O/manifest.json" ] || cp "$M" "$O/manifest.json" || fail 'cannot stage Force A/B manifest'
check || fail 'Force A/B source or fixture changed'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'Force parity prerequisite stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'Force parity prerequisite failed'
check || fail 'Force A/B source or fixture changed after parity'
python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" "$W/build/Release/mtg" "$CSRC" \
    > "$O/candidate.version" 2>&1 || fail 'Force candidate binary provenance failed'
python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" "$C/build/Release/mtg" "$BSRC" \
    > "$O/control.version" 2>&1 || fail 'Force control binary provenance failed'
unset MTG_DUEL_CENSUS MTG_DUEL_NC_K MTG_DUEL_NC MTG_DUEL_AGREE MTG_DUEL_VIEWER_PROC
for arm in candidate control; do
    check || fail 'Force A/B source or fixture changed during run'
    if [ "$arm" = candidate ]; then BIN=$W/build/Release/mtg; else BIN=$C/build/Release/mtg; fi
    mkdir -p "$O/$arm/trace"
    bash "$R/scripts/box_lane.sh" --slots 2 --cap-gb 6 -- \
        env -C "$R" MTG_PGO=0 "$BIN" --batch "$M" --threads 2 \
        --cards-json "$CARDS" --game-log-dir "$O/$arm" --game-trace-dir "$O/$arm/trace" --resume \
        > "$O/$arm/batch.out" 2> "$O/$arm/batch.err"
    rc=$?; printf 'rc=%s\n' "$rc" > "$O/$arm/batch.DONE"
    [ "$rc" -eq 0 ] || fail "Force $arm batch failed"
done
python3 "$VERIFY" > "$O/result.txt" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/compare.DONE"
[ "$rc" -eq 0 ] || fail 'Force paired comparison failed'
check || fail 'Force A/B source or fixture changed after comparison'
printf 'rc=0\n' > "$O/ALL.DONE"
