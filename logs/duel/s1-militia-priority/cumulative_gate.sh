#!/usr/bin/env bash
# Full Linux validation of the cumulative S1 priority tip after final capture.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_militia_priority_wt
O=$R/build/scratch/duel/s1_militia_cumulative_gate
P=$R/build/scratch/duel/s1_attach_target_ci_fix_fast_gate
PIN=1ca09710941936b5e860da1203003f1505b530b3
SRC=0cf39a9daa34b811f716702f0bea0aec77925f36
TEST=2dbaaf78ba8286cc148ff299ef62e6fb3e1ee23c
mkdir -p "$O" "$R/build/wt/duel-s1-militia-priority"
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
