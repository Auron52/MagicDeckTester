#!/usr/bin/env bash
# Source-pinned K8 Snow cohort proves an actual Jorn attack on the corrected branch.
set -u
R=/workspaces/MagicDeckTester
W=$R/build/scratch/duel/s1_jorn_priority_wt
O=$R/build/scratch/duel/s1_jorn_timing_validation/attack_probe
P=$R/build/scratch/duel/s1_jorn_timing_gate
M=$R/logs/duel/s1-jorn-priority/attack_probe_manifest.json
VERIFY=$R/logs/duel/s1-jorn-priority/verify_attack_probe.py
CARDS=$R/src/cards/data/cards.json
PIN=19d19513fe869ab0031858c2396439fe2bbb0acf
SRC=38b9aba67eed50934b0c0f683b1d773baab3e43e
TEST=93c310d277a5b6ea905d8a97a71452d2ccdba16f
DECKS=01c14fa5b923876d36c5adeef740382b6292e47d
mkdir -p "$O/trace"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = "$PIN" ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
    [ "$(git -C "$W" rev-parse HEAD:test)" = "$TEST" ] &&
    [ "$(git -C "$W" rev-parse HEAD:decks)" = "$DECKS" ] &&
    [ "$(git -C "$R" rev-parse HEAD:decks)" = "$DECKS" ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test decks)" ] &&
    [ -z "$(git -C "$R" status --porcelain -- decks)" ] &&
    [ "$(sha256sum "$M" | cut -d' ' -f1)" = 6c77cdf76b72e578dffe0d5e88e2edb9245edf8db4dba0e0219d31bdde21b571 ] &&
    [ "$(sha256sum "$VERIFY" | cut -d' ' -f1)" = bd2f6ac11bb0b986de8dfb78340142a32d4b4141eed0717725435615bc4ebb32 ] &&
    [ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ]
}
[ ! -e "$O/ALL.DONE" ] && [ ! -e "$O/STOPPED" ] || fail 'Jorn attack probe already terminal'
check || fail 'Jorn source or attack fixture changed'
until [ -e "$P/ALL.DONE" ]; do
    [ ! -e "$P/STOPPED" ] || fail 'Jorn Linux gate stopped'
    sleep 30
done
[ "$(cat "$P/ALL.DONE")" = rc=0 ] || fail 'Jorn Linux gate failed'
check || fail 'Jorn source or attack fixture changed after build'
python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" "$W/build/Release/mtg" "$SRC" \
    > "$O/binary.version" 2>&1 || fail 'Jorn binary provenance failed'
bash "$R/scripts/box_lane.sh" --slots 2 --cap-gb 6 -- \
    env -C "$R" MTG_PGO=0 "$W/build/Release/mtg" --batch "$M" --threads 2 \
    --cards-json "$CARDS" --game-log-dir "$O" --game-trace-dir "$O/trace" --resume \
    > "$O/batch.out" 2> "$O/batch.err"
rc=$?; printf 'rc=%s\n' "$rc" > "$O/batch.DONE"
[ "$rc" -eq 0 ] || fail 'Jorn attack probe batch failed'
python3 "$VERIFY" "$O" "$M" > "$O/result.txt" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/verify.DONE"
[ "$rc" -eq 0 ] || fail 'candidate Jorn attack not covered'
check || fail 'Jorn source or attack fixture changed after batch'
printf 'rc=0\n' > "$O/ALL.DONE"
