#!/usr/bin/env bash
set -u
R=/workspaces/MagicDeckTester
W=$R/.claude/worktrees/duel-s1-k8-integration
O=$R/build/scratch/duel/s1_k8_integration/routes
V=$R/build/scratch/duel/viewer_c15
CARDS=$R/build/scratch/duel/tpland2/cards_wt.json
PIN=34b95e2aed6bd7eac726ab73099d074c99acba85
SRC=70dd0afca3e5ec87935d9a833fbade71e3a7df7c
TEST=9a5816a0fb4f92320d9c080714bca33981bf3350
mkdir -p "$O"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = "$PIN" ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = "$TEST" ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test)" ] &&
    [ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ] &&
    [ "$(sha256sum "$V/trace_e2e.py" | cut -d' ' -f1)" = 9b62abbfa024951e25def6ebad6c7cbd2efba13f813574a8553968f26ed30f32 ] &&
    [ "$(sha256sum "$V/cmp_e2e.py" | cut -d' ' -f1)" = 45db4a1f25b4cf16fbf413783ec06055e498e4ff334599c2a595dba1c29c204f ]
}
until [ -e "$R/build/scratch/duel/s1_k8_integration/ALL.DONE" ]; do
    [ ! -e "$R/build/scratch/duel/s1_k8_integration/STOPPED" ] || fail 'S1 source gate stopped'
    sleep 30
done
[ "$(cat "$R/build/scratch/duel/s1_k8_integration/ALL.DONE")" = rc=0 ] || fail 'S1 source gate failed'
check || fail 'source or inputs changed before replay'
python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" \
    "$W/build/Release/mtg" "$SRC" > "$O/binary.version" 2>&1 || fail 'binary provenance failed'
for seed in 21 7 43; do
    for route in inproc split; do
        check || fail 'source or inputs changed during replay'
        d="$O/$seed/$route"
        mkdir -p "$d"
        bash "$R/scripts/box_lane.sh" --slots 1 --cap-gb 6 -- \
            env -C "$R" MTG_PGO=0 MTG_DUEL_NC_K=8 TRACE_FALLBACK_AI=1 \
            python3 "$V/trace_e2e.py" "$W/build/Release/mtg" "$d" \
            'decks/Enchanted Evening/Enchanted Evening.cod' \
            'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod' \
            "$seed" "$((seed + 100))" "$route" "$CARDS" --act > "$d/out.log" 2> "$d/err.log"
        rc=$?; printf 'rc=%s\n' "$rc" > "$d/run.DONE"
        [ "$rc" -eq 0 ] || fail "seed $seed $route replay failed"
    done
    python3 "$V/cmp_e2e.py" "$O/$seed/inproc" "$O/$seed/split" > "$O/$seed/compare.txt" 2>&1
    rc=$?; printf 'rc=%s\n' "$rc" > "$O/$seed/DONE"
    [ "$rc" -eq 0 ] || fail "seed $seed parity failed"
done
check || fail 'source or inputs changed after replay'
printf 'rc=0\n' > "$O/ALL.DONE"
