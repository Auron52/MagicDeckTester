#!/usr/bin/env bash
# Validate Bogbeast's priority point after the Harbin tip.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_bogbeast_priority_wt
O=$R/build/scratch/duel/s1_bogbeast_serial_gate
P=$R/build/scratch/duel/s1_harbin_serial_gate
PIN=ccf8f8f2f65ff0a55dd4c5601d5e599ca1ed4319
SRC=403e7697d9cc0468fd7f4be3e914826dad1bfc08
TEST=d670bfb291d9e73e35c79446df018030b66ce3f8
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
    [ ! -e "$P/STOPPED" ] || fail 'Harbin gate stopped'
    [ ! -e "$P/SUPERSEDED" ] || fail 'Harbin gate superseded'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'Harbin gate failed'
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
