#!/bin/bash
set -uo pipefail
S=/workspaces/MagicDeckTester/build/scratch/coin-fiery-ab/r3
W=/workspaces/MagicDeckTester/.claude/worktrees/coin-fiery-target-20261228
cd "$W"
echo $$ > "$S/chain.pid"
while [ ! -e "$S/build.DONE" ]; do sleep 30; done
grep -q '^rc=0 ' "$S/build.DONE" || { echo 'build failed' > "$S/chain.DONE"; exit 3; }
(
  exec 8>/workspaces/MagicDeckTester/build/claude-side.lock
  flock 8
  date -u +%FT%TZ > "$S/units.STARTED"
  bash scripts/box_lane.sh --slots 2 --cap-gb 2 -- env MTG_PGO=0 MTG_FIERY_OPPOSING_DOMINANCE=0 /usr/bin/time -f 'maxrss_kb=%M wall=%e' -o "$S/units.time" ./build/Release/mtg-test > "$S/units.out" 2> "$S/units.err"
  rc=$?
  echo "rc=$rc $(date -u +%FT%TZ)" > "$S/units.DONE"
  exit "$rc"
)
rc=$?
if [ "$rc" -ne 0 ]; then echo "units rc=$rc" > "$S/chain.DONE"; exit "$rc"; fi
bash "$S/run_b.sh"
rc=$?
echo "B rc=$rc $(date -u +%FT%TZ)" > "$S/chain.DONE"
exit "$rc"
