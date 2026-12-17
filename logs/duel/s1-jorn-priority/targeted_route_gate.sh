#!/usr/bin/env bash
# Corrected Jorn: compare one Snow viewer game through in-process and split routes.
# The set3 batch replay at e174/g07 had an actual Jorn attack; this interactive
# route probe checks transport parity, while attack_probe_gate.sh checks the
# trigger on a candidate merged batch replay.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_jorn_priority_wt
O=$R/build/scratch/duel/s1_jorn_timing_validation/routes
P=$R/build/scratch/duel/s1_jorn_timing_validation/id
V=$R/build/scratch/duel/viewer_c15
TRACE=$R/logs/duel/s1-priority-route/trace_e2e_gi.py
CARDS=$R/build/scratch/duel/tpland2/cards_wt.json
EE='decks/Enchanted Evening/Enchanted Evening.cod'
SNOW='decks/Snow/Snow.cod'
PIN=19d19513fe869ab0031858c2396439fe2bbb0acf
SRC=38b9aba67eed50934b0c0f683b1d773baab3e43e
TEST=93c310d277a5b6ea905d8a97a71452d2ccdba16f
DECKS=01c14fa5b923876d36c5adeef740382b6292e47d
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
    [ "$(sha256sum "$TRACE" | cut -d' ' -f1)" = c7c7328e462e4fe0c01f454fc085fa75ed7decb6c01ba5867614f3883f043333 ] &&
    [ "$(sha256sum "$V/cmp_e2e.py" | cut -d' ' -f1)" = 45db4a1f25b4cf16fbf413783ec06055e498e4ff334599c2a595dba1c29c204f ] &&
    [ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ] &&
    [ "$(sha256sum "$R/$EE" | cut -d' ' -f1)" = 2a3c673d2b707cc29b5022e1eb9c63f2dc7102197ba2f460247e4c8edfc3ab47 ] &&
    [ "$(sha256sum "$R/decks/Enchanted Evening/Enchanted Evening.profile.json" | cut -d' ' -f1)" = f3a641e64dc16236e13d757ddc693395735ededbb000218b2bd41c653575bb3d ] &&
    [ "$(sha256sum "$R/$SNOW" | cut -d' ' -f1)" = f74421fb9dea92642dc0ba9c801295fc00e6bb505306e684edf8bd4f4e582011 ] &&
    [ "$(sha256sum "$R/decks/Snow/Snow.profile.json" | cut -d' ' -f1)" = 739c93857358e7b4c059bf28d3e138f560ad90d98d2b436d7c13e63dd0f6ecde ]
}
[ ! -e "$O/ALL.DONE" ] && [ ! -e "$O/STOPPED" ] || fail 'Jorn route gate already terminal'
check || fail 'Jorn source or route fixture changed'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'Jorn identity gate stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'Jorn identity gate failed'
check || fail 'Jorn source or route fixture changed after identity'
python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" "$W/build/Release/mtg" "$SRC" \
    > "$O/binary.version" 2>&1 || fail 'Jorn binary provenance failed'
for route in inproc split; do
    check || fail 'Jorn source or route fixture changed during replay'
    d=$O/$route
    mkdir -p "$d"
    bash "$R/scripts/box_lane.sh" --slots 1 --cap-gb 6 -- \
        env -C "$R" MTG_PGO=0 MTG_DUEL_NC_K=8 TRACE_FALLBACK_AI=1 \
        python3 "$TRACE" "$W/build/Release/mtg" "$d" "$EE" "$SNOW" \
        8200175 8100008 "$route" "$CARDS" --game-index 7 > "$d/out.log" 2> "$d/err.log"
    rc=$?; printf 'rc=%s\n' "$rc" > "$d/run.DONE"
    [ "$rc" -eq 0 ] || fail "Jorn $route replay failed"
done
python3 "$V/cmp_e2e.py" "$O/inproc" "$O/split" > "$O/compare.txt" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/compare.DONE"
[ "$rc" -eq 0 ] || fail 'Jorn in-process/split parity failed'
if rg -q '\[duel-split\] GAP' "$O"; then fail 'Jorn split route has GAP'; fi
check || fail 'Jorn source or route fixture changed after replay'
printf 'rc=0\n' > "$O/ALL.DONE"
