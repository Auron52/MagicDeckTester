#!/usr/bin/env bash
# One exact-source Linux gate for the cumulative S1 priority tip after final capture.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_double_team_priority_wt
O=$R/build/scratch/duel/s1_double_team_cumulative_gate
P=$R/build/scratch/duel/s1_attach_target_ci_fix_fast_gate
PIN=095ad7f5c7f3b72643c9969ae3c8b8ee0b6b0480
SRC=e67cb27bb4a246d467daf4ee6fb9d540a10966b6
TEST=bde0c137c8ba0f3bed0d9bf48a55c76181df40b4
CI='ci=49979185061 sha=095ad7f5c7f3b72643c9969ae3c8b8ee0b6b0480 conclusion=success'
mkdir -p "$O"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = "$PIN" ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = "$TEST" ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test)" ]
}
check || fail 'source or tests changed before gate'
until [ -e "$O/WINDOWS.OK" ]; do
    [ ! -e "$O/WINDOWS.FAIL" ] || fail 'exact-source Windows CI failed'
    sleep 30
done
[ "$(cat "$O/WINDOWS.OK")" = "$CI" ] || fail 'Windows marker has wrong source or run'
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
