#!/usr/bin/env bash
set -u
# Claude 2026-12-17: copy of audit300_gate.sh WITHOUT the BOX.lock flock. The K16 extension (lock holder)
# is in a seed-serialised long tail on ~5 cores; CLAUDE.md: start the next big process in that case.
# Only this audit and changed_trace_gate (which waits on this ALL.DONE) take BOX.lock.
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_attach_target_ci_fix_wt
O=$R/build/scratch/duel/s1_attach_target_validation
P=$R/build/scratch/duel/s1_attach_target_ci_fix_fast_gate
CARDS=$R/build/scratch/duel/tpland2/cards_wt.json
PIN=0f462937a8e28b8dc74a7d9381a71ada6212ca7e
SRC=775e11b4660ee339f8a265f726a427e56879dc18
TEST=1fe9c7fb2846f32e55a043d3cf96ca7df89f00c4
mkdir -p "$O"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = "$PIN" ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = "$TEST" ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test)" ] &&
    [ "$(git -C "$R" rev-parse HEAD:src)" = 4db1d4e630796ad5ed00609a1141e2969ec2e1c3 ] &&
    [ -z "$(git -C "$R" status --porcelain -- src)" ] &&
    [ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ] &&
    [ "$(sha256sum "$O/manifest300_k8.json" | cut -d' ' -f1)" = 133e4e4ad5535c6fc3a27c02d8683165ed05396ba8407609366080b23c324906 ]
}
[ ! -e "$O/ALL.DONE" ] && [ ! -e "$O/STOPPED" ] || fail 'audit already has a terminal marker'
check || fail 'frozen source or fixture changed'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'final fast source gate stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'final fast source gate failed'
check || fail 'frozen source or fixture changed after build'
printf '%s\n' "$(nproc)" > "$O/workers.txt"
bash "$R/logs/duel/s1-attach-target/audit300_under_lock.sh"
rc=$?; [ "$rc" -eq 0 ] || fail '300-game audit failed'
check || fail 'frozen source or fixture changed after audit'
printf 'rc=0\n' > "$O/ALL.DONE"
