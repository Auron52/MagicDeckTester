"""d8/b0 recovery backstop for fresh1017 later/lost games (both arms), small lane, i129 PGO.

usage: recover1019.py <tag> <deck>:<gi> [<deck>:<gi> ...]
Each target gets an original and an A job at depth 8 / budget 0 / ignore_play_profile, flags taken from
the fresh1017 manifest arm templates. Output S8/recover1019-<tag>/.
"""
from pathlib import Path
import copy, datetime, hashlib, json, os, re, subprocess, sys

root = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
src = s8 / 'fresh1017'
tag, targets = sys.argv[1], [(t.split(':')[0], int(t.split(':')[1])) for t in sys.argv[2:]]
d = s8 / ('recover1019-' + tag)
d.mkdir()
fm = json.loads((src / 'meta.json').read_text())
binary = Path(os.environ.get('RECOVER_BINARY', fm['binary']))   # RECOVER_BINARY: a candidate build (sha recorded)
bin_sha = hashlib.sha256(binary.read_bytes()).hexdigest()
assert 'RECOVER_BINARY' in os.environ or bin_sha == fm['binary_sha256']
tmpl = {}
for j in json.loads((src / 'manifest.json').read_text())['jobs']:
    arm, rest = j['name'].split('__', 1)
    tmpl.setdefault((rest.rsplit('_fresh_c', 1)[0], arm), j)
jobs = []
for deck, gi in targets:
    for arm in os.environ.get('RECOVER_ARMS', 'old,trial').split(','):
        j = copy.deepcopy(tmpl[(deck, arm)])
        j.update(name=f'{arm}__{deck}_{gi}_d8b0', games=1, seed=gi, game_index=gi, depth=8, budget_ms=0,
                 ignore_play_profile=True)
        jobs.append(j)
(d / 'manifest.json').write_text(json.dumps(dict(same_seed_inflight=0, jobs=jobs), indent=2) + '\n')
meta = dict(status='RUNNING', started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(), binary=str(binary),
            binary_sha256=bin_sha, targets=[f'{a}:{b}' for a, b in targets], workers=2, rss_cap_gb=16,
            scope='d8/b0 recovery backstop for fresh1017 later games; small lane 2 slots x 8 GB.')
(d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
env = dict(os.environ, MTG_FD_ORACLE='1', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
for k in list(env):
    if k.startswith(('MTG_P16', 'MTG_P17', 'MTG_MANA_', 'MTG_AUGMENT_', 'MTG_AA_HOLD', 'MTG_EDF_HOLD', 'MTG_FLUCT')) and k != 'MTG_MANA_SOLVER_PLAY_STATS':
        env.pop(k)
with (d / 'batch.out').open('w') as out, (d / 'batch.err').open('w') as err:
    rc = subprocess.call(['bash', 'scripts/box_lane.sh', '--slots', '2', '--cap-gb', '8', '--', str(binary), '--batch',
                          str(d / 'manifest.json'), '--threads', '2', '--game-log-dir', str(d / 'wins'),
                          '--game-trace-dir', str(d / 'traces')], cwd=root, env=env, stdout=out, stderr=err)
raw = (d / 'batch.err').read_text()
res = {}
for j in jobs:
    p = d / 'wins' / (j['name'] + '.wins')
    if p.exists():
        a = p.read_text().split()
        res[j['name']] = dict(wt=int(a[1]), digest=a[2])
meta.update(status='COMPLETE' if rc == 0 else 'FAILED', engine_own_exit=rc, results=res,
            cli_banners=len(re.findall(r'depth=8 budget=0ms source=cli', raw)),
            completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
(d / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
print(json.dumps(res), 'exit', rc)
