#!/usr/bin/env bash
set -u
R=/workspaces/MagicDeckTester
O=$R/build/scratch/duel/s1_attach_target_validation
CARDS=$R/build/scratch/duel/tpland2/cards_wt.json
M=$O/manifest300_k8.json
fail() { printf '%s\n' "$1" > "$O/STOPPED"; exit 1; }
for arm in base candidate; do
    if [ "$arm" = base ]; then
        W=$R
        SRC=4db1d4e630796ad5ed00609a1141e2969ec2e1c3
    else
        W=$R/build/scratch/duel/s1_attach_target_ci_fix_wt
        SRC=775e11b4660ee339f8a265f726a427e56879dc18
    fi
    env -C "$W" bash ./build.sh pgo > "$O/$arm.pgo_build.log" 2>&1 || fail "$arm PGO build failed"
    [ "$(cat "$W/build/PGO/SRC_TREE")" = "$SRC" ] || fail "$arm PGO source stamp mismatch"
    cp -p "$W/build/PGO/mtg" "$O/$arm.mtg" || fail "$arm PGO snapshot failed"
    python3 "$R/logs/duel/s1-attach-target/check_pgo_binary.py" "$O/$arm.mtg" "$SRC" \
        > "$O/$arm.version" 2>&1 || fail "$arm PGO provenance failed"
    sha256sum "$O/$arm.mtg" > "$O/$arm.sha256"
done
for arm in base candidate; do
    d=$O/$arm
    mkdir -p "$d"
    env -C "$R" MTG_PGO=0 MTG_RSS_CAP_GB=24 "$O/$arm.mtg" \
        --batch "$M" --threads "$(cat "$O/workers.txt")" --cards-json "$CARDS" \
        --game-log-dir "$d" --resume > "$d/batch.out" 2> "$d/batch.err"
    rc=$?; printf 'rc=%s\n' "$rc" > "$d/DONE"
    [ "$rc" -eq 0 ] || fail "$arm 300-game batch failed"
done
python3 "$R/logs/duel/s1-attach-target/audit300_k8.py" > "$O/report.txt" 2>&1
rc=$?; printf 'rc=%s\n' "$rc" > "$O/report.DONE"
[ "$rc" -eq 0 ] || fail 'strict audit reader failed'
