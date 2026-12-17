#!/usr/bin/env bash
# Validate Kalonian Hydra's priority point after the attack-token tip.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_double_team_priority_wt
O=$R/build/scratch/duel/s1_double_team_priority_serial_gate
P=$R/build/scratch/duel/s1_create_token_priority_serial_gate
PIN=095ad7f5c7f3b72643c9969ae3c8b8ee0b6b0480
SRC=e67cb27bb4a246d467daf4ee6fb9d540a10966b6
TEST=bde0c137c8ba0f3bed0d9bf48a55c76181df40b4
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
    [ ! -e "$P/STOPPED" ] || fail 'attack-token gate stopped'
    [ ! -e "$P/SUPERSEDED" ] || fail 'attack-token gate superseded'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'attack-token gate failed'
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
