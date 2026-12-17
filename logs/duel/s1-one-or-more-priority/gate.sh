#!/usr/bin/env bash
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_one_or_more_priority_wt
O=$R/build/scratch/duel/s1_one_or_more_priority_gate
P=$R/build/scratch/duel/s1_land_search_priority_gate
PIN=2989e5ad218f9150874d43c14013e245b509c9d4
SRC=c5f362cbe2c68344871b24ccb7531c112c4e0ef4
TEST=27d9857b4df486bd644ae51aecd4870afef580d0
mkdir -p "$O" "$R/build/wt/duel-s1-one-or-more-priority"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = "$PIN" ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = "$TEST" ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test)" ]
}
check || fail 'source or tests changed before parent gate'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'Titan priority parent gate stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'Titan priority parent gate failed'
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
