from pathlib import Path
import datetime, hashlib, json, os, re, subprocess
root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
source = s8 / 'recover1019-f1059b'
d = s8 / 'recover1019-f1059b-trial30'
d.mkdir(exist_ok=False)
binary = s8 / 'mtg-i137-fd'
sha = hashlib.sha256(binary.read_bytes()).hexdigest()
assert sha == '9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af'
assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=root, text=True).strip() == 'af72a96edba169359c4d9b0ca5653be1109c6c9a'
all_jobs = json.loads((source / 'manifest.json').read_text())['jobs']
jobs = [j for j in all_jobs if j['name'].startswith('trial__')]
assert len(jobs) == 6 and all(j['depth'] == 8 and j['budget_ms'] == 0 and j['games'] == 1 and j['ignore_play_profile'] for j in jobs)
(d / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
meta = {'status': 'RUNNING', 'started_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'source_manifest': str(source / 'manifest.json'), 'binary': str(binary), 'binary_sha256': sha,
        'source_tree': 'af72a96edba169359c4d9b0ca5653be1109c6c9a',
        'jobs': [j['name'] for j in jobs], 'workers': 1, 'rss_cap_gb': 30,
        'scope': 'A-only fresh1059 later-game d8/b0 recovery, sequential high-memory retry after 2-worker cap16 exit137'}
(d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
env = dict(os.environ, MTG_FD_ORACLE='1', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
for k in list(env):
    if k.startswith(('MTG_P16', 'MTG_P17', 'MTG_MANA_', 'MTG_AUGMENT_', 'MTG_AA_HOLD', 'MTG_EDF_HOLD', 'MTG_FLUCT')) and k != 'MTG_MANA_SOLVER_PLAY_STATS': env.pop(k)
with (d / 'batch.out').open('w') as out, (d / 'batch.err').open('w') as err:
    rc = subprocess.call(['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '30', '--', str(binary), '--batch', str(d / 'manifest.json'), '--threads', '1', '--game-log-dir', str(d / 'wins'), '--game-trace-dir', str(d / 'traces')], cwd=root, env=env, stdout=out, stderr=err)
raw = (d / 'batch.err').read_text()
results = {}
for j in jobs:
    p = d / 'wins' / (j['name'] + '.wins')
    if p.exists():
        a = p.read_text().split()
        results[j['name']] = {'wt': int(a[1]), 'digest': a[2]}
meta.update(status='COMPLETE' if rc == 0 else 'FAILED', engine_own_exit=rc, results=results,
            cli_banners=len(re.findall(r'depth=8 budget=0ms source=cli', raw)),
            completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
(d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
print(json.dumps({'exit': rc, 'results': results}), flush=True)
