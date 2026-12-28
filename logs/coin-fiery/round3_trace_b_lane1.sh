#!/bin/bash
# Explicit root coordination exception: B only, no side lock; shared lane still governs admission.
set -uo pipefail
S=/workspaces/MagicDeckTester/build/scratch/coin-fiery-ab/r3
W=/workspaces/MagicDeckTester/.claude/worktrees/coin-fiery-target-20261228
cd "$W"
echo $$ > "$S/trace_chain.pid"
grep -q '^rc=0 ' "$S/trace_A.DONE" || exit 3
[ ! -e "$S/trace_B.STARTED" ] || { echo 'Refusing duplicate B trace' >&2; exit 4; }
while :; do
  available=$(awk '/MemAvailable:/ {print $2}' /proc/meminfo)
  if [ "$available" -lt 6291456 ]; then sleep 10; continue; fi
  bash scripts/box_lane.sh --slots 1 --cap-gb 3 -- bash -c '
    set -uo pipefail
    s=$1
    available=$(awk '\''/MemAvailable:/ {print $2}'\'' /proc/meminfo)
    [ "$available" -ge 6291456 ] || exit 75
    python3 - "$s/trace_identity.json" <<'\''PY'\''
import hashlib,json,subprocess,sys
from pathlib import Path
expected=json.loads(Path(sys.argv[1]).read_text())["B"]
assert subprocess.check_output(["git","rev-parse","HEAD:src"],text=True).strip()==expected["src"]
assert not subprocess.check_output(["git","status","--porcelain","--","src"],text=True).strip()
assert hashlib.sha256(Path("build/Release/mtg").read_bytes()).hexdigest()==expected["binary_sha256"]
PY
    rc=$?
    [ "$rc" -eq 0 ] || exit "$rc"
    [ ! -e "$s/trace_B.STARTED" ] || exit 4
    printf "available_kb=%s CPU=2 threads=1 lane=1 cap_gb=3 side_exception=root\n" "$available" > "$s/trace_B.admission"
    date -u +%FT%TZ > "$s/trace_B.STARTED"
    taskset -c 2 env MTG_PGO=0 MTG_FIERY_OPPOSING_DOMINANCE=0 /usr/bin/time -f "maxrss_kb=%M wall=%e" -o "$s/trace_B.time" ./build/Release/mtg --batch "$s/trace_B.json" --threads 1 --game-trace-dir "$s/traces/B" > "$s/trace_B.out" 2> "$s/trace_B.err"
  ' bash "$S" > "$S/trace_B.lane.log" 2>&1
  rc=$?
  [ "$rc" -eq 75 ] && { sleep 10; continue; }
  echo "rc=$rc $(date -u +%FT%TZ)" > "$S/trace_B.DONE"
  echo "rc=$rc $(date -u +%FT%TZ)" > "$S/trace_chain.DONE"
  exit "$rc"
done
