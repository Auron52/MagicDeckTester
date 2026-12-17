#!/usr/bin/env bash
# Claude 2026-12-17: overlap the 300-game audit's candidate arm with the base arm's one-game tail.
# audit300_under_lock.sh runs base THEN candidate (a barrier); base sat at 299/300 on one 3h+ game with
# the box ~67% idle. Before this runs, the gate (audit300_gate_nolock.sh) is killed and the under_lock
# bash is SIGSTOPped, so it can never start its own candidate batch. Its base child keeps running; when
# it exits it stays a zombie of the stopped parent, so its real exit code is read from /proc stat
# field 52. This script then does exactly what under_lock + gate would have done: candidate batch with
# the same binary/manifest/cards/flags (threads 12 instead of nproc, for memory beside K16 -- thread
# count does not change outcomes), DONE markers, the pinned reader, the gate's check(), ALL.DONE.
set -u
R=/workspaces/MagicDeckTester
O=$R/build/scratch/duel/s1_attach_target_validation
CARDS=$R/build/scratch/duel/tpland2/cards_wt.json
M=$O/manifest300_k8.json
W=$R/build/scratch/duel/s1_attach_target_ci_fix_wt
UL=$1        # stopped audit300_under_lock.sh bash
BASE=$2      # its running base.mtg child
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = 0f462937a8e28b8dc74a7d9381a71ada6212ca7e ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = 775e11b4660ee339f8a265f726a427e56879dc18 ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = 1fe9c7fb2846f32e55a043d3cf96ca7df89f00c4 ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test)" ] &&
    [ "$(git -C "$R" rev-parse HEAD:src)" = 4db1d4e630796ad5ed00609a1141e2969ec2e1c3 ] &&
    [ -z "$(git -C "$R" status --porcelain -- src)" ] &&
    [ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ] &&
    [ "$(sha256sum "$M" | cut -d' ' -f1)" = 133e4e4ad5535c6fc3a27c02d8683165ed05396ba8407609366080b23c324906 ]
}
grep -q '^State:.*T' /proc/$UL/status || fail "early candidate: under_lock $UL is not stopped"
[ ! -e "$O/candidate" ] || fail 'early candidate: candidate dir already exists'
sha256sum -c "$O/candidate.sha256" >/dev/null 2>&1 || fail 'early candidate: candidate binary changed'
d=$O/candidate; mkdir -p "$d"
env -C "$R" MTG_PGO=0 MTG_RSS_CAP_GB=24 "$O/candidate.mtg" \
    --batch "$M" --threads 12 --cards-json "$CARDS" \
    --game-log-dir "$d" --resume > "$d/batch.out" 2> "$d/batch.err"
rc=$?; printf 'rc=%s\n' "$rc" > "$d/DONE"
[ "$rc" -eq 0 ] || fail 'candidate 300-game batch failed'
# Wait for the base batch: running, then a zombie of the stopped under_lock.
while [ -e /proc/$BASE ] && ! grep -q '^State:.*Z' /proc/$BASE/status; do sleep 30; done
[ -e /proc/$BASE ] || fail 'early candidate: base exit status lost (process reaped)'
code=$(awk '{print $NF}' /proc/$BASE/stat)        # field 52 exit_code, wait(2) encoding
[ $((code & 127)) -eq 0 ] || fail "base batch killed by signal $((code & 127))"
brc=$(( (code >> 8) & 255 ))
printf 'rc=%s\n' "$brc" > "$O/base/DONE"
[ "$brc" -eq 0 ] || fail 'base 300-game batch failed'
kill -KILL "$UL"
python3 "$R/logs/duel/s1-attach-target/audit300_k8.py" > "$O/report.txt" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/report.DONE"
[ "$rc" -eq 0 ] || fail 'strict audit reader failed'
check || fail 'frozen source or fixture changed after audit'
printf 'rc=0\n' > "$O/ALL.DONE"
