from pathlib import Path
import copy
import datetime
import hashlib
import json
import os
import subprocess

main = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
candidate = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
binary = s8 / 'bpcomp1057/mtg-bpc1-dg'
sha = hashlib.sha256(binary.read_bytes()).hexdigest()
assert sha == 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
source = subprocess.check_output(['git', 'rev-parse', '65b01c460:src'], cwd=candidate, text=True).strip()
assert source == '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
mode = os.environ.get('DG_MODE', 'play')
assert mode in ('play', 'd8', 'gods_a')
out = s8 / f'bpcomp1057-dg-{mode}-1064'
out.mkdir(exist_ok=False)

edf = main / 'logs/mana-proto-a/bpcomp1057-edf-focused'
jobs = copy.deepcopy(json.loads((edf / ('bpc1-play' if mode != 'd8' else 'all-d8') / 'manifest.json').read_text())['jobs']) if mode != 'gods_a' else []
if mode == 'play':
    gods = main / 'logs/mana-proto-a/bpcomp1057-gods1519162/budget-sweep/p17/on20/manifest.json'
    jobs += copy.deepcopy(json.loads(gods.read_text())['jobs'])
if mode == 'gods_a':
    gods = main / 'logs/mana-proto-a/bpcomp1057-gods1519162/manifest.json'
    jobs = [copy.deepcopy(j) for j in json.loads(gods.read_text())['jobs'] if j['name'].startswith('trial__')]
assert len(jobs) == (7 if mode == 'play' else 6 if mode == 'd8' else 1)

for guard in (0, 1):
    d = out / f'guard{guard}'
    d.mkdir()
    (d / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
            'binary_sha256': sha, 'source_tree': source, 'candidate_commit': '65b01c460',
            'guard': guard, 'mode': mode, 'threads': 1, 'rss_cap_gb': 8}
    (d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = dict(os.environ, MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD=str(guard),
               MTG_FD_ORACLE='1', MTG_DUMP_UNITS='1', MTG_P16_TRACE='1', MTG_P17_LEDGER='1')
    with (d / 'batch.out').open('w') as stdout, (d / 'batch.err').open('w') as stderr:
        rc = subprocess.call(['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '8', '--',
                              str(binary), '--batch', str(d / 'manifest.json'), '--threads', '1',
                              '--game-log-dir', str(d / 'wins')],
                             cwd=candidate, env=env, stdout=stdout, stderr=stderr)
    results = {}
    for job in jobs:
        stem = job['name']
        win = d / 'wins' / (stem + '.wins')
        units = d / 'wins' / (stem + '.units')
        if win.exists() and units.exists():
            w = win.read_text().split()
            u = units.read_text().split()
            results[stem] = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
    raw = (d / 'batch.err').read_text()
    meta.update(status='COMPLETE' if rc == 0 else 'FAILED', engine_exit=rc, results=results,
                fd_lines=[line for line in raw.splitlines() if '[fd-diverge]' in line],
                completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
    (d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'mode': mode, 'guard': guard, 'exit': rc, 'results': results}), flush=True)
