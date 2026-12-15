#!/usr/bin/env bash
# Fifth fresh held-out population for the fixed composite+guard candidate.
# The manifest was dry-run checked against the published 1532000 block with
# only the seed and game_index fields advanced by 1,000.
set -uo pipefail

ROOT=/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a
S8=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8
cd "$ROOT" || exit 2
export FRESH_NAME=bpcomp1057dg-full-shipped-1533000
export FRESH_ROOT=/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd
export FRESH_SEED=1533000 FRESH_CHUNKS=100 FRESH_WORKERS=24 FRESH_RSS_CAP_GB=12
export FRESH_BINARY="$S8/bpcomp1057/mtg-bpc1-dg"
export FRESH_BINARY_SHA=bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4
export FRESH_SRC_TREE=949c0e3d77b59231a04f6c6305b34a6a76b31b12
export FRESH_SRC_COMMIT=841e0598e
export FRESH_EXPECT_MANIFEST_SHA=65162ad4b234715505e707282b0de6a0f6de2d5e6f75afcc2c027e4a6ac58103
export FRESH_SCOPE='Fixed composite+guard candidate, held-out 1533000-1533999, 69 decks, shipped play profiles including Jumbo20, original vs A, exact shared flags, no adoption/default/GT/ledger/reference change.'
export MTG_BP_DEV_SEQ_ALL=1 MTG_DVS_DEFER_DEPTH_GUARD=1
unset FRESH_DECKS FRESH_JUMBO_BUDGET_MS FRESH_PREP_ONLY

LOG="$S8/$FRESH_NAME.log"
if [ -e "$S8/$FRESH_NAME" ] || [ -e "$LOG" ]; then
    echo "Fresh population output already exists: $S8/$FRESH_NAME or $LOG" >&2
    exit 2
fi
taskset -c 4-27 python3 logs/mana-proto-a/fresh1017-prep/freshN.py > "$LOG" 2>&1
rc=$?
echo "fresh rc=$rc" >> "$LOG"
n=0
while [ "$rc" -eq 137 ] && [ "$n" -lt 3 ]; do
    n=$((n + 1))
    RESUME_WORKERS=20 RESUME_RSS_CAP_GB=12 taskset -c 4-23 \
        python3 logs/mana-proto-a/fresh1017-prep/resumeN.py >> "$LOG" 2>&1
    rc=$?
    echo "resume$n rc=$rc" >> "$LOG"
done
if [ "$rc" -eq 0 ]; then
    taskset -c 4-27 python3 logs/mana-proto-a/fresh1017-prep/analyze1017.py >> "$LOG" 2>&1
    final=$?
else
    final=$rc
fi
echo "final rc=$final (engine $rc)" >> "$LOG"
exit "$final"
