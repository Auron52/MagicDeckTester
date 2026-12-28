#!/bin/bash
# Parent-approved four-game diagnosis; preserve both measured binaries and all play settings.
set -uo pipefail
S=/workspaces/MagicDeckTester/build/scratch/coin-fiery-ab/r3
W=/workspaces/MagicDeckTester/.claude/worktrees
echo $$ > "$S/trace_chain.pid"
while [ ! -e "$S/recovery_chain.DONE" ]; do sleep 30; done
grep -q '^rc=0 ' "$S/recovery_chain.DONE" || exit 3
[ ! -e "$S/trace.STARTED" ] || { echo 'Refusing duplicate trace launch' >&2; exit 4; }
date -u +%FT%TZ > "$S/trace.STARTED"
for arm in A B; do
  tree=coin-fiery-target-20261228
  [ "$arm" = A ] && tree=coin-fiery-base-20261228
  cd "$W/$tree"
  python3 - "$S/trace_identity.json" "$arm" <<'PY'
import hashlib,json,subprocess,sys
from pathlib import Path
expected=json.loads(Path(sys.argv[1]).read_text())[sys.argv[2]]
assert subprocess.check_output(['git','rev-parse','HEAD:src'],text=True).strip()==expected['src']
assert not subprocess.check_output(['git','status','--porcelain','--','src'],text=True).strip()
assert hashlib.sha256(Path('build/Release/mtg').read_bytes()).hexdigest()==expected['binary_sha256']
PY
  rc=$?
  [ "$rc" -eq 0 ] || { echo "identity rc=$rc arm=$arm" > "$S/trace_chain.DONE"; exit "$rc"; }
  (
    exec 8>/workspaces/MagicDeckTester/build/claude-side.lock
    flock 8
    date -u +%FT%TZ > "$S/trace_$arm.STARTED"
    bash scripts/box_lane.sh --slots 2 --cap-gb 2 -- env MTG_PGO=0 MTG_FIERY_OPPOSING_DOMINANCE=0 /usr/bin/time -f 'maxrss_kb=%M wall=%e' -o "$S/trace_$arm.time" ./build/Release/mtg --batch "$S/trace_$arm.json" --threads 2 --game-trace-dir "$S/traces/$arm" > "$S/trace_$arm.out" 2> "$S/trace_$arm.err"
    rc=$?
    echo "rc=$rc $(date -u +%FT%TZ)" > "$S/trace_$arm.DONE"
    exit "$rc"
  )
  rc=$?
  [ "$rc" -eq 0 ] || { echo "rc=$rc arm=$arm" > "$S/trace_chain.DONE"; exit "$rc"; }
done
echo "rc=0 $(date -u +%FT%TZ)" > "$S/trace_chain.DONE"
