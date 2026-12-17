#!/usr/bin/env bash
# One full Linux gate on the cumulative S1 priority tip. The earlier point
# branches are validated again here with their complete source and test trees.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_refind_count_wt
O=$R/build/scratch/duel/s1_refind_cumulative_gate
P=$R/build/scratch/duel/s1_attach_target_fast_gate
PIN=0b0b4b3ecfb643455ea48dc736dd19a326b936ed
SRC=2c081011c1f0cb0e5b585c3e10567f10787b9a44
TEST=c032c25c5495ecdf9904eebc73cbbddfe0157238
mkdir -p "$O" "$R/build/wt/duel-s1-refind-count"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = "$PIN" ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = "$TEST" ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test)" ]
}
check || fail 'source or tests changed before capture gate'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'final capture fast gate stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'final capture fast gate failed'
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
