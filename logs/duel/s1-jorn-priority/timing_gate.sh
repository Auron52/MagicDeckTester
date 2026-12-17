#!/usr/bin/env bash
# Exact-source Linux gate for corrected Jorn attack-untap timing.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_jorn_priority_wt
O=$R/build/scratch/duel/s1_jorn_timing_gate
OLD=$R/build/scratch/duel/s1_jorn_priority_gate
P=$R/build/scratch/duel/s1_guide_priority_gate
PIN=19d19513fe869ab0031858c2396439fe2bbb0acf
SRC=38b9aba67eed50934b0c0f683b1d773baab3e43e
TEST=93c310d277a5b6ea905d8a97a71452d2ccdba16f
CI="ci=50032264805 sha=$PIN conclusion=success"
mkdir -p "$O"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = "$PIN" ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = "$TEST" ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test)" ]
}
[ ! -e "$O/ALL.DONE" ] && [ ! -e "$O/STOPPED" ] || fail 'Jorn gate already terminal'
[ -e "$OLD/SUPERSEDED" ] && [ -e "$OLD/STOPPED" ] && [ ! -e "$OLD/build.log" ] || \
    fail 'old Jorn gate was not stopped before its build'
check || fail 'Jorn source or tests changed before gate'
until [ -e "$O/WINDOWS.OK" ]; do
    result=$(gh run view 50032264805 --json status,conclusion,headSha \
        --jq '[.status,.conclusion,.headSha] | join(" ")' 2>/dev/null || true)
    if [ "$result" = "completed success $PIN" ]; then
        printf '%s\n' "$CI" > "$O/WINDOWS.OK"
        break
    fi
    if [[ "$result" == completed\ * ]]; then fail "Jorn Windows CI ended: $result"; fi
    sleep 120
done
[ "$(cat "$O/WINDOWS.OK")" = "$CI" ] || fail 'Windows marker has wrong source or run'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'Guide parent gate stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'Guide parent gate failed'
check || fail 'Jorn source or tests changed before build'
bash "$R/scripts/box_lane.sh" --slots 2 --cap-gb 4 -- \
    env -C "$W" MTG_BUILD_JOBS=2 bash ./build.sh release -- --target mtg mtg-test > "$O/build.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/build.DONE"
[ "$rc" -eq 0 ] || fail 'Jorn Linux Release build failed'
check || fail 'Jorn source or tests changed after build'
bash "$R/scripts/box_lane.sh" --slots 1 --cap-gb 6 -- \
    env -C "$W" build/Release/mtg-test --no-colors > "$O/units.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/units.DONE"
[ "$rc" -eq 0 ] || fail 'Jorn full unit tests failed'
check || fail 'Jorn source or tests changed after units'
bash "$R/scripts/box_lane.sh" --slots 1 --cap-gb 6 -- \
    env -C "$W" build/Release/mtg-test '-tc=Duel S1:*' --no-colors > "$O/focused.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/focused.DONE"
[ "$rc" -eq 0 ] || fail 'Jorn focused S1 tests failed'
check || fail 'Jorn source or tests changed after focused tests'
printf 'rc=0\n' > "$O/ALL.DONE"
