#!/usr/bin/env bash
# Trace every changed game from the exact 300/arm final-capture audit.
# Claude 2026-12-17: copy of changed_trace_gate.sh WITHOUT the BOX.lock flock (K16 extension holds it in
# a ~5-core long tail; the audit it follows also runs unlocked via audit300_gate_nolock.sh).
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_attach_target_ci_fix_wt
O=$R/build/scratch/duel/s1_attach_target_validation
T=$O/changed_trace
M=$O/manifest300_k8.json
CARDS=$R/build/scratch/duel/tpland2/cards_wt.json
SRC=775e11b4660ee339f8a265f726a427e56879dc18
mkdir -p "$T"
fail() { printf '%s\n' "$1" > "$T/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = 0f462937a8e28b8dc74a7d9381a71ada6212ca7e ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = 1fe9c7fb2846f32e55a043d3cf96ca7df89f00c4 ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test)" ] &&
    [ "$(git -C "$R" rev-parse HEAD:src)" = 4db1d4e630796ad5ed00609a1141e2969ec2e1c3 ] &&
    [ -z "$(git -C "$R" status --porcelain -- src)" ] &&
    [ "$(sha256sum "$M" | cut -d' ' -f1)" = 133e4e4ad5535c6fc3a27c02d8683165ed05396ba8407609366080b23c324906 ] &&
    [ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ] &&
    [ "$(sha256sum "$R/logs/duel/s1-attach-target/prepare_changed_trace.py" | cut -d' ' -f1)" = f8db5cfcfd1f7efcd2c3a2cdd93ad782747c786c6f6c2172fd8ff7f760852586 ] &&
    [ "$(sha256sum "$R/logs/duel/s1-attach-target/verify_changed_trace.py" | cut -d' ' -f1)" = 58a35c291556ed87a86bebbbcb8045504adc19de7d303cd8b42bf821db5934cc ] &&
    [ "$(sha256sum "$R/logs/duel/s1-attach-target/changed_trace_under_lock.sh" | cut -d' ' -f1)" = d41b0ad2757adf6a27d85c5cc25aa91e77d0dd3ed74e9499b854756787751673 ]
}
[ ! -e "$T/ALL.DONE" ] && [ ! -e "$T/STOPPED" ] || fail 'changed trace gate already terminal'
check || fail 'source or audit fixture changed'
until [ -e "$O/ALL.DONE" ]; do
    [ ! -e "$O/STOPPED" ] || fail '300-game audit stopped'
    sleep 30
done
[ "$(cat "$O/ALL.DONE")" = rc=0 ] || fail '300-game audit failed'
check || fail 'source or audit fixture changed after audit'
for arm in base candidate; do
    sha256sum -c "$O/$arm.sha256" > "$T/$arm.binary_check" 2>&1 || fail "$arm frozen binary changed"
done
python3 "$R/logs/duel/s1-attach-target/prepare_changed_trace.py" > "$T/prepare.txt" 2>&1 || fail 'changed manifest preparation failed'
if [ ! -s "$T/names.txt" ]; then
    printf 'PASS: no changed game requires a trace\n' > "$T/result.txt"
    printf 'rc=0\n' > "$T/ALL.DONE"
    exit 0
fi
bash "$R/logs/duel/s1-attach-target/changed_trace_under_lock.sh"
rc=$?; [ "$rc" -eq 0 ] || fail 'targeted trace batch failed'
python3 "$R/logs/duel/s1-attach-target/verify_changed_trace.py" > "$T/result.txt" 2>&1 || fail 'targeted trace verification failed'
check || fail 'source or audit fixture changed after traces'
printf 'rc=0\n' > "$T/ALL.DONE"
