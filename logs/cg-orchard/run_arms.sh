#!/bin/bash
# usage: run_arms.sh <run-name> <threads> <arm1> [arm2 ...]   (arms are dirs under arms/ with mtg + cards.json)
# Runs each arm's mtg --batch over the CG manifest, sequentially, under the box-wide big lock.
S=/workspaces/MagicDeckTester/build/scratch/claude-cg-orchard
run=$1; th=$2; shift 2
out=$S/runs/$run; mkdir -p $out
cd /workspaces/MagicDeckTester/.claude/worktrees/cg-orchard-claude
exec 9>/workspaces/MagicDeckTester/build/scratch/claude_box.lock
[ "${NOLOCK:-0}" = 1 ] || flock 9
for arm in "$@"; do
  a=$S/arms/$arm
  mkdir -p $out/$arm
  st=$(date +%s)
  MTG_RSS_CAP_GB=${MTG_RSS_CAP_GB:-12} $a/mtg --batch ${MANIFEST:-$S/cg_manifest.json} --threads $th --cards-json $a/cards.json \
     --game-log-dir $out/$arm > $out/$arm.log 2> $out/$arm.err
  echo "$arm rc=$? secs=$(( $(date +%s)-st ))" >> $out/STATUS
done
echo DONE >> $out/STATUS
