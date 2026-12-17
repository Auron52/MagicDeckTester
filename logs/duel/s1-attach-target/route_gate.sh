#!/usr/bin/env bash
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_attach_target_ci_fix_wt
O=$R/build/scratch/duel/s1_attach_target_validation/routes
P=$R/build/scratch/duel/s1_attach_target_ci_fix_fast_gate
V=$R/build/scratch/duel/viewer_c15
CARDS=$R/build/scratch/duel/tpland2/cards_wt.json
SRC=775e11b4660ee339f8a265f726a427e56879dc18
mkdir -p "$O"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = 0f462937a8e28b8dc74a7d9381a71ada6212ca7e ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = 1fe9c7fb2846f32e55a043d3cf96ca7df89f00c4 ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test)" ] &&
    [ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ] &&
    [ "$(sha256sum "$V/trace_e2e.py" | cut -d' ' -f1)" = 9b62abbfa024951e25def6ebad6c7cbd2efba13f813574a8553968f26ed30f32 ] &&
    [ "$(sha256sum "$V/cmp_e2e.py" | cut -d' ' -f1)" = 45db4a1f25b4cf16fbf413783ec06055e498e4ff334599c2a595dba1c29c204f ]
}
check || fail 'source or route fixture changed'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'final fast source gate stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'final fast source gate failed'
check || fail 'source or route fixture changed after build'
python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" "$W/build/Release/mtg" "$SRC" \
    > "$O/binary.version" 2>&1 || fail 'binary provenance failed'
for seed in 21 7 43; do
    for route in inproc split; do
        check || fail 'source or route fixture changed during replay'
        d=$O/$seed/$route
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
check || fail 'source or route fixture changed after replay'
printf 'rc=0\n' > "$O/ALL.DONE"
