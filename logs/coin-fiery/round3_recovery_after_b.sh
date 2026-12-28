#!/bin/bash
set -uo pipefail
S=/workspaces/MagicDeckTester/build/scratch/coin-fiery-ab/r3
W=/workspaces/MagicDeckTester/.claude/worktrees/coin-fiery-target-20261228
cd "$W"
echo $$ > "$S/recovery_chain.pid"
while [ ! -e "$S/chain.DONE" ]; do sleep 30; done
grep -q '^B rc=0 ' "$S/chain.DONE" || { echo 'prerequisite failed' > "$S/recovery_chain.DONE"; exit 3; }
python3 logs/coin-fiery/round3_compare.py "$S/../r2/A.out" "$S/B.out" "$S/manifest_B.json" > "$S/comparison.json" || exit 4
python3 - "$S" <<'PYINNER'
import json,sys
from pathlib import Path
s=Path(sys.argv[1]); result=json.loads((s/'comparison.json').read_text())
byname={j['name']:j for j in json.loads((s/'manifest_B.json').read_text())['jobs']}
jobs=[]
for name,old,new in result['all']['slower']:
    for depth,budget in ((5,80),(5,320),(8,0)):
        job=dict(byname[name]); job.update(name=f'{name}_d{depth}b{budget}',depth=depth,budget_ms=budget,ignore_play_profile=True)
        jobs.append(job)
(s/'recovery_manifest.json').write_text(json.dumps({'jobs':jobs},indent=2)+'\n')
print('slower',result['all']['slower'],'pooled recovery jobs',len(jobs))
PYINNER
rc=$?
if [ "$rc" -ne 0 ]; then echo "manifest rc=$rc" > "$S/recovery_chain.DONE"; exit "$rc"; fi
if python3 -c 'import json,sys;sys.exit(not json.load(open(sys.argv[1]))["jobs"])' "$S/recovery_manifest.json"; then
  exec 8>/workspaces/MagicDeckTester/build/claude-side.lock
  flock 8
  date -u +%FT%TZ > "$S/recovery.STARTED"
  bash scripts/box_lane.sh --slots 2 --cap-gb 2 -- env MTG_PGO=0 MTG_FIERY_OPPOSING_DOMINANCE=0 /usr/bin/time -f 'maxrss_kb=%M wall=%e' -o "$S/recovery.time" ./build/Release/mtg --batch "$S/recovery_manifest.json" --threads 2 > "$S/recovery.out" 2> "$S/recovery.err"
  rc=$?
  echo "rc=$rc $(date -u +%FT%TZ)" > "$S/recovery.DONE"
else
  rc=0
  echo "zero slower games $(date -u +%FT%TZ)" > "$S/recovery.DONE"
fi
echo "rc=$rc $(date -u +%FT%TZ)" > "$S/recovery_chain.DONE"
exit "$rc"
