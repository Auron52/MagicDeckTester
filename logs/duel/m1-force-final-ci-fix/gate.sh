#!/usr/bin/env bash
# Exact-source Linux gate for the corrected combined M1 Force candidate.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/m1_force_final_ci_fix_wt
O=$R/build/scratch/duel/m1_force_final_ci_fix_gate
P=$R/build/scratch/duel/s1_double_team_cumulative_gate
OLD=$R/build/scratch/duel/m1_force_final_gate
PIN=dc1d0a4e3d9f9f56bbef86521977a1d10eb8f74b
SRC=763692c86f1461b9bf825a0a5c2ebe3bf7760f87
TEST=503e9d85534b148a811fd105d21fe35011e220d5
CI="ci=49999187553 sha=$PIN conclusion=success"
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
    result=$(gh run view 49999187553 --json status,conclusion,headSha \
        --jq '[.status,.conclusion,.headSha] | join(" ")' 2>/dev/null || true)
    if [ "$result" = "completed success $PIN" ]; then
        printf '%s\n' "$CI" > "$O/WINDOWS.OK"
        break
    fi
    if [[ "$result" == completed\ * ]]; then fail "corrected combined Windows CI ended: $result"; fi
    sleep 120
done
[ "$(cat "$O/WINDOWS.OK")" = "$CI" ] || fail 'Windows marker has wrong source or run'
# Let the already queued Hydra build and obsolete combined gate release the lane.
until [ -e "$P/ALL.DONE" ] || [ -e "$P/STOPPED" ]; do sleep 30; done
until [ -e "$OLD/ALL.DONE" ] || [ -e "$OLD/STOPPED" ]; do
    kill -0 3036549 2>/dev/null || fail 'obsolete combined gate vanished without a marker'
    sleep 30
done
check || fail 'source or tests changed before build'
bash "$R/scripts/box_lane.sh" --slots 2 --cap-gb 4 -- \
    env -C "$W" MTG_BUILD_JOBS=2 bash ./build.sh release -- --target mtg mtg-test > "$O/build.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/build.DONE"
[ "$rc" -eq 0 ] || fail 'corrected combined Linux Release build failed'
check || fail 'source or tests changed after build'
bash "$R/scripts/box_lane.sh" --slots 1 --cap-gb 6 -- \
    env -C "$W" build/Release/mtg-test --no-colors > "$O/units.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/units.DONE"
[ "$rc" -eq 0 ] || fail 'corrected combined full unit tests failed'
check || fail 'source or tests changed after full units'
bash "$R/scripts/box_lane.sh" --slots 1 --cap-gb 6 -- \
    env -C "$W" build/Release/mtg-test '-tc=Duel M1:*' --no-colors > "$O/focused.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/focused.DONE"
[ "$rc" -eq 0 ] || fail 'corrected combined M1 focused tests failed'
check || fail 'source or tests changed after focused tests'
printf 'rc=0\n' > "$O/ALL.DONE"
