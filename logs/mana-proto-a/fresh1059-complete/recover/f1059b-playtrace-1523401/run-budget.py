from pathlib import Path
import copy
import datetime
import hashlib
import json
import os
import re
import subprocess

root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
outdir = s8 / 'recover1019-f1059b-budget-1523401'
outdir.mkdir(exist_ok=False)
binary = s8 / 'mtg-i137-fd'
sha = hashlib.sha256(binary.read_bytes()).hexdigest()
assert sha == '9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af'
source = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=root, text=True).strip()
assert source == 'af72a96edba169359c4d9b0ca5653be1109c6c9a'
fresh = json.loads((s8 / 'fresh1059/manifest.json').read_text())['jobs']
seed = 1523401
jobs = []
for budget in (20, 40, 80):
    for arm in ('old', 'trial'):
        matches = [j for j in fresh if j['name'].startswith(arm + '__AccomplishedAlchemist_')
                   and j['seed'] <= seed < j['seed'] + j['games']]
        assert len(matches) == 1
        job = copy.deepcopy(matches[0])
        job.update(name=f'{arm}__AccomplishedAlchemist_{seed}_b{budget}', games=1,
                   seed=seed, game_index=seed, budget_ms=budget)
        jobs.append(job)
(outdir / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
meta = {'status': 'RUNNING', 'started_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'binary_sha256': sha, 'source_tree': source, 'jobs': [j['name'] for j in jobs],
        'threads': 1, 'rss_cap_gb': 8, 'scope': 'Alchemist 1523401 play-budget sensitivity'}
(outdir / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
env = dict(os.environ, MTG_FD_ORACLE='1', MTG_DUMP_UNITS='1')
with (outdir / 'batch.out').open('w') as stdout, (outdir / 'batch.err').open('w') as stderr:
    rc = subprocess.call(['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '8', '--',
                          str(binary), '--batch', str(outdir / 'manifest.json'), '--threads', '1',
                          '--game-log-dir', str(outdir / 'wins')],
                         cwd=root, env=env, stdout=stdout, stderr=stderr)
raw = (outdir / 'batch.err').read_text()
results = {}
for job in jobs:
    win = outdir / 'wins' / (job['name'] + '.wins')
    units = outdir / 'wins' / (job['name'] + '.units')
    if win.exists() and units.exists():
        w = win.read_text().split()
        u = units.read_text().split()
        results[job['name']] = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
meta.update(status='COMPLETE' if rc == 0 else 'FAILED', engine_exit=rc, results=results,
            cli_banners=len(re.findall(r'\[play\].*budget=(?:20|40|80)ms source=', raw)),
            fd_lines=[line for line in raw.splitlines() if '[fd-diverge]' in line],
            completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
(outdir / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
print(json.dumps({'exit': rc, 'results': results}), flush=True)
