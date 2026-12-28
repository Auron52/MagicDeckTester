#!/bin/bash
# One pooled B arm; historical A is r2/A.out. Resource-only change from inherited2x6runner.
set -uo pipefail
S=/workspaces/MagicDeckTester/build/scratch/coin-fiery-ab/r3
W=/workspaces/MagicDeckTester/.claude/worktrees/coin-fiery-target-20261228
cd "$W"
[ ! -e "$S/b.STARTED" ] || { echo "Refusing duplicate B launch" >&2; exit 2; }
grep -q '^rc=0 ' "$S/build.DONE" || exit 3
grep -q '^rc=0 ' "$S/units.DONE" || exit 3
[ "$(git rev-parse HEAD:src)" = "$(git rev-parse addd7992d:src)" ] || exit 3
[ -z "$(git status --porcelain -- src)" ] || exit 3
echo $$ > "$S/b.pid"
exec 8>/workspaces/MagicDeckTester/build/claude-side.lock
flock 8
printf 'OWNER Codex /root/coin_round3 PID%s started %s; one batch2threads lane2slots cap4GB; DONE %s/b.DONE\n' "$$" "$(date -u +%FT%TZ)" "$S" > /workspaces/MagicDeckTester/build/claude-side.lock.owner
date -u +%FT%TZ > "$S/b.STARTED"
bash scripts/box_lane.sh --slots 2 --cap-gb 2 -- env MTG_PGO=0 MTG_FIERY_OPPOSING_DOMINANCE=0 /usr/bin/time -f 'maxrss_kb=%M wall=%e' -o "$S/B.time" ./build/Release/mtg --batch "$S/manifest_B.json" --threads 2 > "$S/B.out" 2> "$S/B.err"
rc=$?
echo "rc=$rc $(date -u +%FT%TZ)" > "$S/b.DONE"
exit "$rc"
