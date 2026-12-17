#!/usr/bin/env bash
# Re-run the previously blocked M1 Force focused test with a legal green pitch.
set -u
R=/workspaces/MagicDeckTester
W=$R/.claude/worktrees/duel-m1-force-survival
O=$R/build/scratch/duel/m1_force_fixture_gate
PIN=4733b4992d2da8fca1d4d9197a46b9203e849ab4
SRC=de6cce9ef5ffdb8ba4394424d0e96695eb8e3256
TEST=5cd6a160b97a08f03c7e051dfc1c30500898e2df
mkdir -p "$O"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = "$PIN" ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = "$TEST" ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test)" ]
}
check || fail 'source or tests changed before build'
bash "$R/scripts/box_lane.sh" --slots 1 --cap-gb 4 -- \
    env -C "$W" MTG_BUILD_JOBS=1 bash ./build.sh release -- --target mtg-test > "$O/build.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/build.DONE"
[ "$rc" -eq 0 ] || fail 'release test build failed'
check || fail 'source or tests changed after build'
bash "$R/scripts/box_lane.sh" --slots 1 --cap-gb 6 -- \
    env -C "$W" build/Release/mtg-test '-tc=Duel M1:*' --no-colors > "$O/focused.log" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/focused.DONE"
[ "$rc" -eq 0 ] || fail 'focused M1 test failed'
check || fail 'source or tests changed after focused tests'
printf 'rc=0\n' > "$O/ALL.DONE"
