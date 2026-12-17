#!/usr/bin/env bash
# Claude 2026-12-17: Ulamog attack-trigger coverage via the b_start_perms fixture, on BOTH the Ulamog
# child (bce2005ed) and the Guide child (221f98cf1), since a child may not land on an ancestor's result.
# Replaces only the Ulamog half of s1-guide-priority/attack_probe_gate.sh, whose Guide half PASSED
# (3 Goblin Guide attacks) while both historical Cyclone seeds never cast Ulamog under the current engine.
set -u
R=/workspaces/MagicDeckTester
M=$R/logs/duel/s1-exile-top-priority/ulamog_fixture_manifest.json
VERIFY=$R/logs/duel/s1-exile-top-priority/verify_ulamog_fixture.py
CARDS=$R/src/cards/data/cards.json
OUT=$R/build/scratch/duel/s1_exile_top_priority_validation/ulamog_fixture
mkdir -p "$OUT"
fail() { printf '%s\n' "$1" > "$OUT/STOPPED"; exit 1; }
[ ! -e "$OUT/ALL.DONE" ] && [ ! -e "$OUT/STOPPED" ] || fail 'fixture probe already terminal'
[ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ] || fail 'cards.json changed'
sha256sum "$M" "$VERIFY" > "$OUT/inputs.sha256"
for arm in ulamog guide; do
    if [ "$arm" = ulamog ]; then
        W=$R/build/scratch/duel/s1_exile_top_priority_wt; PIN=bce2005ed28b1ac23a0d7f5ae4ee456bc0b0db67
        SRC=21f4eda19aed0c57674ab653fb455fcd96cc01e4
    else
        W=$R/build/scratch/duel/s1_guide_priority_wt; PIN=221f98cf1986daec543b52a10740bad3b0bff9e5
        SRC=ac3c71baf2e1aff9e3621b222e14e702c08a4f61
    fi
    O=$OUT/$arm; mkdir -p "$O/trace"
    [ "$(git -C "$W" rev-parse HEAD)" = "$PIN" ] && [ "$(git -C "$W" rev-parse HEAD:src)" = "$SRC" ] &&
        [ -z "$(git -C "$W" status --porcelain -- src)" ] || fail "$arm source changed"
    python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" "$W/build/Release/mtg" "$SRC" \
        > "$O/binary.version" 2>&1 || fail "$arm binary provenance failed"
    bash "$R/scripts/box_lane.sh" --slots 2 --cap-gb 6 -- \
        env -C "$R" MTG_PGO=0 "$W/build/Release/mtg" --batch "$M" --threads 2 \
        --cards-json "$CARDS" --game-log-dir "$O" --game-trace-dir "$O/trace" --resume \
        > "$O/batch.out" 2> "$O/batch.err"
    rc=$?; printf 'rc=%s\n' "$rc" > "$O/batch.DONE"
    [ "$rc" -eq 0 ] || fail "$arm fixture batch failed"
    python3 "$VERIFY" "$O" "$M" > "$O/result.txt" 2>&1
    rc=$?; printf 'rc=%s\n' "$rc" > "$O/verify.DONE"
    [ "$rc" -eq 0 ] || fail "$arm Ulamog fixture coverage missing"
done
printf 'rc=0\n' > "$OUT/ALL.DONE"
