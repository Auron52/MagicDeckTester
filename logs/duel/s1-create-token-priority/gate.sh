#!/usr/bin/env bash
# Validate the declaration-captured attack-token priority points after Bogbeast.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_create_token_priority_wt
O=$R/build/scratch/duel/s1_create_token_priority_serial_gate
P=$R/build/scratch/duel/s1_bogbeast_serial_gate
PIN=9a3fb8803ff2902869d8856b6c5113dfbb1d933b
SRC=b9b95912d14b82c5d84a94d32ef4a084c2abd21e
TEST=42c692b036dd0bcf0da8f20aec6ee8b9b4e10906
mkdir -p "$O"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = "$PIN" ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = "$TEST" ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test)" ]
}
check || fail 'source or tests changed before parent gate'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'Bogbeast gate stopped'
    [ ! -e "$P/SUPERSEDED" ] || fail 'Bogbeast gate superseded'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'Bogbeast gate failed'
check || fail 'source or tests changed before build'
bash "$R/scripts/box_lane.sh" --slots 2 --cap-gb 4 -- \
    env -C "$W" MTG_BUILD_JOBS=2 bash ./build.sh release -- --target mtg mtg-test > "$O/build.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/build.DONE"
[ "$rc" -eq 0 ] || fail 'release build failed'
check || fail 'source or tests changed after build'
bash "$R/scripts/box_lane.sh" --slots 1 --cap-gb 6 -- \
    env -C "$W" build/Release/mtg-test --no-colors > "$O/units.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/units.DONE"
[ "$rc" -eq 0 ] || fail 'full unit tests failed'
check || fail 'source or tests changed after units'
printf 'rc=0\n' > "$O/ALL.DONE"
