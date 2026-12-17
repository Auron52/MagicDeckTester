#!/usr/bin/env bash
# In-process/split parity on known Goblin Guide and Ulamog attack seed pairs.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_guide_priority_wt
O=$R/build/scratch/duel/s1_guide_priority_validation/routes
P=$R/build/scratch/duel/s1_guide_priority_gate
V=$R/build/scratch/duel/viewer_c15
TRACE=$R/logs/duel/s1-priority-route/trace_e2e_gi.py
CARDS=$R/build/scratch/duel/tpland2/cards_wt.json
EE='decks/Enchanted Evening/Enchanted Evening.cod'
GUIDE='decks/1 Drop Burn/1 Drop Burn.cod'
ULAMOG='decks/Unpredictable Cyclone/Unpredictable Cyclone.cod'
PIN=221f98cf1986daec543b52a10740bad3b0bff9e5
SRC=ac3c71baf2e1aff9e3621b222e14e702c08a4f61
TEST=aea83a7fb4f6f834985e422009f83b2ee7c6f483
mkdir -p "$O"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = "$PIN" ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = "$TEST" ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test)" ] &&
    [ "$(sha256sum "$TRACE" | cut -d' ' -f1)" = c7c7328e462e4fe0c01f454fc085fa75ed7decb6c01ba5867614f3883f043333 ] &&
    [ "$(sha256sum "$V/cmp_e2e.py" | cut -d' ' -f1)" = 45db4a1f25b4cf16fbf413783ec06055e498e4ff334599c2a595dba1c29c204f ] &&
    [ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ] &&
    [ "$(sha256sum "$R/$EE" | cut -d' ' -f1)" = 2a3c673d2b707cc29b5022e1eb9c63f2dc7102197ba2f460247e4c8edfc3ab47 ] &&
    [ "$(sha256sum "$R/decks/Enchanted Evening/Enchanted Evening.profile.json" | cut -d' ' -f1)" = f3a641e64dc16236e13d757ddc693395735ededbb000218b2bd41c653575bb3d ] &&
    [ "$(sha256sum "$R/$GUIDE" | cut -d' ' -f1)" = 1a17414402f8a6b0cbf73f3daa6b02ba77e99d5c52efc75a67a821dcc2bd5f70 ] &&
    [ "$(sha256sum "$R/decks/1 Drop Burn/1 Drop Burn.profile.json" | cut -d' ' -f1)" = b2d70bda37c56d4e223817a185cc1b299a7e2e2410053a32688f4b2eacb0202d ] &&
    [ "$(sha256sum "$R/$ULAMOG" | cut -d' ' -f1)" = ce48b46ea3475521cb07e4e4ac18a6c5f88ca9bacc846a886fb088f14fc71d6b ] &&
    [ "$(sha256sum "$R/decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json" | cut -d' ' -f1)" = 4c037b2bd5045f039308a051793f76731ce2fb20a7f55b1a7b1f95edc043681a ]
}
[ ! -e "$O/ALL.DONE" ] && [ ! -e "$O/STOPPED" ] || fail 'targeted route gate already terminal'
check || fail 'source or route fixture changed'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'Guide Linux gate stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'Guide Linux gate failed'
check || fail 'source or route fixture changed after build'
python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" "$W/build/Release/mtg" "$SRC" \
    > "$O/binary.version" 2>&1 || fail 'binary provenance failed'
# B's game indices and seeds come from already-traced attack games in set4_child_human and set3.
for fixture in guide ulamog; do
    if [ "$fixture" = guide ]; then seed=8200171; opp_seed=8100002; gi=1; opp=$GUIDE;
    else seed=8200018; opp_seed=8100020; gi=19; opp=$ULAMOG; fi
    for route in inproc split; do
        check || fail 'source or route fixture changed during replay'
        d=$O/$fixture/$route
        mkdir -p "$d"
        bash "$R/scripts/box_lane.sh" --slots 1 --cap-gb 6 -- \
            env -C "$R" MTG_PGO=0 MTG_DUEL_NC_K=8 TRACE_FALLBACK_AI=1 \
            python3 "$TRACE" "$W/build/Release/mtg" "$d" "$EE" "$opp" \
            "$seed" "$opp_seed" "$route" "$CARDS" --game-index "$gi" > "$d/out.log" 2> "$d/err.log"
        rc=$?; printf 'rc=%s\n' "$rc" > "$d/run.DONE"
        [ "$rc" -eq 0 ] || fail "$fixture $route replay failed"
    done
    python3 "$V/cmp_e2e.py" "$O/$fixture/inproc" "$O/$fixture/split" \
        > "$O/$fixture/compare.txt" 2>&1
    rc=$?; printf 'rc=%s\n' "$rc" > "$O/$fixture/DONE"
    [ "$rc" -eq 0 ] || fail "$fixture parity failed"
    if rg -q '\[duel-split\] GAP' "$O/$fixture"; then fail "$fixture split route has GAP"; fi
done
check || fail 'source or route fixture changed after replay'
printf 'rc=0\n' > "$O/ALL.DONE"
