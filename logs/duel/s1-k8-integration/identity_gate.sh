#!/usr/bin/env bash
set -u
R=/workspaces/MagicDeckTester
W=$R/.claude/worktrees/duel-s1-k8-integration
O=$R/build/scratch/duel/s1_k8_integration/id
M=$R/build/scratch/duel/s0/m/id.json
CARDS=$R/src/cards/data/cards.json
mkdir -p "$O"
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
check() {
    [ "$(git -C "$W" rev-parse HEAD)" = 34b95e2aed6bd7eac726ab73099d074c99acba85 ] &&
    [ "$(git -C "$W" rev-parse HEAD:src)" = 70dd0afca3e5ec87935d9a833fbade71e3a7df7c ] &&
    [ "$(git -C "$R" rev-parse HEAD:src)" = 4db1d4e630796ad5ed00609a1141e2969ec2e1c3 ] &&
    [ -z "$(git -C "$W" status --porcelain -- src test)" ] &&
    [ "$(sha256sum "$M" | cut -d' ' -f1)" = 1ee1a53cea0895f8ef37761c855e778ac6143696a3524871c9e305a545ca3139 ] &&
    [ "$(sha256sum "$CARDS" | cut -d' ' -f1)" = 32973138d1b73adbf30791a7cd31668659d21f411bc9125c6f4189797c5e6ea5 ]
}
until [ -e "$R/build/scratch/duel/s1_k8_integration/ALL.DONE" ]; do
    [ ! -e "$R/build/scratch/duel/s1_k8_integration/STOPPED" ] || fail 'source or unit gate stopped'
    sleep 30
done
[ "$(cat "$R/build/scratch/duel/s1_k8_integration/ALL.DONE")" = rc=0 ] || fail 'source or unit gate failed'
check || fail 'source or fixture changed'
cp -p "$R/build/Release/mtg" "$O/base.mtg" || fail 'baseline binary snapshot failed'
cp -p "$W/build/Release/mtg" "$O/candidate.mtg" || fail 'candidate binary snapshot failed'
python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" "$O/base.mtg" 4db1d4e630796ad5ed00609a1141e2969ec2e1c3 \
    > "$O/base.version" 2>&1 || fail 'baseline binary provenance failed'
python3 "$R/build/scratch/duel/m1forcesurvival/ab/check_binary.py" "$O/candidate.mtg" 70dd0afca3e5ec87935d9a833fbade71e3a7df7c \
    > "$O/candidate.version" 2>&1 || fail 'candidate binary provenance failed'
for arm in base candidate; do
    if [ "$arm" = base ]; then bin=$O/base.mtg; else bin=$O/candidate.mtg; fi
    d=$O/$arm
    mkdir -p "$d"
    bash "$R/scripts/box_lane.sh" --slots 2 --cap-gb 6 -- \
        env -C "$R" MTG_PGO=0 "$bin" --batch "$M" --threads 2 \
        --cards-json "$CARDS" --game-log-dir "$d" --resume \
        > "$d/batch.out" 2> "$d/batch.err"
    rc=$?; printf 'rc=%s\n' "$rc" > "$d/DONE"
    [ "$rc" -eq 0 ] || fail "$arm identity batch failed"
done
python3 "$R/build/scratch/duel/s1_k8_integration/verify_identity.py" > "$O/result.txt" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/verify.DONE"
[ "$rc" -eq 0 ] || fail 'identity comparison failed'
check || fail 'source changed after identity'
printf 'rc=0\n' > "$O/ALL.DONE"
