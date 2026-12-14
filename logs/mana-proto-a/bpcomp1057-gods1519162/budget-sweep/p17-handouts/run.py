from pathlib import Path
import datetime
import hashlib
import json
import os
import subprocess

main = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
candidate = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
cd_trace = os.environ.get('P17_CD_TRACE') == '1'
binary = s8 / ('bpcomp1057/mtg-bpc1-p17cd' if cd_trace else 'bpcomp1057/mtg-bpc1-p17h')
isolate = os.environ.get('P17_HANDOUT_ISOLATE') == '1'
run_name = 'bpcomp1057-p17cd-1063' if cd_trace else 'bpcomp1057-p17handouts-1062'
if isolate:
    run_name = run_name.replace('-106', '-isolate-106')
out = s8 / run_name
out.mkdir(exist_ok=False)
sha = hashlib.sha256(binary.read_bytes()).hexdigest()
assert sha == ('fea5513a881dc0ec1842b13d2887d10d005666d862231b05fddcdbac092b1ac0' if cd_trace else 'ee2d41ca02408779af9e5fae82031628fd21fd67acc0fd051345ee75ec05d30c')
commit = '3c5154c32' if cd_trace else 'f48cb46d1'
source = subprocess.check_output(['git', 'rev-parse', commit + ':src'], cwd=candidate, text=True).strip()
assert source == ('6f3b3750aeaf200d27f25b7b90a10dd695c0be79' if cd_trace else '27bea7356560f785a129c6887bb02d3722b06b97')
template = json.loads((main / 'logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/p17/on20/manifest.json').read_text())
assert len(template['jobs']) == 1
job = template['jobs'][0]
assert job['seed'] == job['game_index'] == 1519162 and job['budget_ms'] == 20 and job['games'] == 1

for lever in (0, 1):
    d = out / f'on{lever}'
    d.mkdir()
    (d / 'manifest.json').write_text(json.dumps(template, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
            'binary_sha256': sha, 'source_tree': source, 'candidate_commit': commit,
            'lever': lever, 'isolate_decision_caches': isolate,
            'scope': 'Gods 1519162 P17 per-pass breakpoint handout diagnostic'}
    (d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = dict(os.environ, MTG_BP_DEV_SEQ_ALL=str(lever), MTG_P16_TRACE='1', MTG_P17_LEDGER='1',
               MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1', MTG_P17_ISOLATE='1' if isolate else '0')
    with (d / 'batch.out').open('w') as stdout, (d / 'batch.err').open('w') as stderr:
        rc = subprocess.call(['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '8', '--',
                              str(binary), '--batch', str(d / 'manifest.json'), '--threads', '1',
                              '--game-log-dir', str(d / 'wins')],
                             cwd=candidate, env=env, stdout=stdout, stderr=stderr)
    name = job['name']
    win = d / 'wins' / (name + '.wins')
    units = d / 'wins' / (name + '.units')
    result = None
    if win.exists() and units.exists():
        w = win.read_text().split()
        u = units.read_text().split()
        result = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
    raw = (d / 'batch.err').read_text()
    meta.update(status='COMPLETE' if rc == 0 else 'FAILED', engine_exit=rc, result=result,
                fd_lines=[line for line in raw.splitlines() if '[fd-diverge]' in line],
                completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
    (d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'lever': lever, 'exit': rc, 'result': result}), flush=True)
