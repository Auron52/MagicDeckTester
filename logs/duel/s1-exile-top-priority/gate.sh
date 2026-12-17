#!/usr/bin/env bash
# Exact-source Linux gate for the Ulamog attack-exile S1 priority point.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_exile_top_priority_wt
O=$R/build/scratch/duel/s1_exile_top_priority_gate
P=$R/build/scratch/duel/s1_double_team_cumulative_gate
LANE_BEFORE=$R/build/scratch/duel/m1_force_final_gate
PIN=bce2005ed28b1ac23a0d7f5ae4ee456bc0b0db67
SRC=21f4eda19aed0c57674ab653fb455fcd96cc01e4
TEST=52ceea8a68f9cc2741e1c63cf6fc10675b70b313
CI="ci=49997509912 sha=$PIN conclusion=success"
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
    result=$(gh run view 49997509912 --json status,conclusion,headSha \
        --jq '[.status,.conclusion,.headSha] | join(" ")' 2>/dev/null || true)
    if [ "$result" = "completed success $PIN" ]; then
        printf '%s\n' "$CI" > "$O/WINDOWS.OK"
        break
    fi
    if [[ "$result" == completed\ * ]]; then fail "Ulamog Windows CI ended: $result"; fi
    sleep 120
done
[ "$(cat "$O/WINDOWS.OK")" = "$CI" ] || fail 'Windows marker has wrong source or run'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'cumulative Hydra parent gate stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'cumulative Hydra parent gate failed'
# The Force integration build was already queued; let it release the lane first.
until [ -e "$LANE_BEFORE/ALL.DONE" ] || [ -e "$LANE_BEFORE/STOPPED" ]; do sleep 30; done
check || fail 'source or tests changed before build'
bash "$R/scripts/box_lane.sh" --slots 2 --cap-gb 4 -- \
    env -C "$W" MTG_BUILD_JOBS=2 bash ./build.sh release -- --target mtg mtg-test > "$O/build.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/build.DONE"
[ "$rc" -eq 0 ] || fail 'Ulamog Linux Release build failed'
check || fail 'source or tests changed after build'
bash "$R/scripts/box_lane.sh" --slots 1 --cap-gb 6 -- \
    env -C "$W" build/Release/mtg-test --no-colors > "$O/units.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/units.DONE"
[ "$rc" -eq 0 ] || fail 'Ulamog full unit tests failed'
check || fail 'source or tests changed after units'
bash "$R/scripts/box_lane.sh" --slots 1 --cap-gb 6 -- \
    env -C "$W" build/Release/mtg-test '-tc=Duel S1:*' --no-colors > "$O/focused.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/focused.DONE"
[ "$rc" -eq 0 ] || fail 'Ulamog focused S1 tests failed'
check || fail 'source or tests changed after focused tests'
printf 'rc=0\n' > "$O/ALL.DONE"
