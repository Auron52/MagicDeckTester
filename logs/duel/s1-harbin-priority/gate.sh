#!/usr/bin/env bash
# Validate Harbin's priority point after the cumulative Raggadragga tip.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_harbin_priority_wt
O=$R/build/scratch/duel/s1_harbin_serial_gate
P=$R/build/scratch/duel/s1_ragga_cumulative_gate
PIN=a0a11f4628cda7f234efd203540fd919981bd6d5
SRC=0225079691a80c388447fad53610ba6fa8fc2bb4
TEST=f353aa3b4999217f5279ce93e18511fbeb68fbcd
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
    [ ! -e "$P/STOPPED" ] || fail 'Raggadragga cumulative gate stopped'
    [ ! -e "$P/SUPERSEDED" ] || fail 'Raggadragga cumulative gate superseded'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'Raggadragga cumulative gate failed'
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
