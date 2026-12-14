"""Run the exact archived q1 jobs with the comparison-only depth guard enabled.

Use after the fresh1059 Alchemist depth-8 recovery run releases the big-run slot.
"""

from pathlib import Path
import datetime
import hashlib
import json
import os
import subprocess

main = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
candidate = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
s8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
binary = s8 / 'bpcomp1057/mtg-bpc1-dg'
out = s8 / 'bpcomp1057-dg-q1-1065'
out.mkdir(exist_ok=False)
sha = hashlib.sha256(binary.read_bytes()).hexdigest()
assert sha == 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
source = subprocess.check_output(['git', 'rev-parse', '65b01c460:src'], cwd=candidate, text=True).strip()
assert source == '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
manifest_bytes = (main / 'logs/mana-proto-a/bpcomp1057-q1/manifest.json').read_bytes()
assert hashlib.sha256(manifest_bytes).hexdigest() == '30ee35a5128312f92be8109ce9688d982c93254588c645c6f333c59655248523'
manifest = json.loads(manifest_bytes)
assert len(manifest['jobs']) == 880 and sum(j['games'] for j in manifest['jobs']) == 8800
(out / 'manifest.json').write_bytes(manifest_bytes)
meta = {'status': 'RUNNING', 'started_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'binary_sha256': sha, 'source_tree': source, 'candidate_commit': '65b01c460',
        'manifest_sha256': hashlib.sha256(manifest_bytes).hexdigest(), 'guard': 1,
        'threads': 2, 'rss_cap_gb': 16, 'scope': 'guard-on q1 matched candidate sample, 880 jobs / 8800 games'}
(out / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
env = dict(os.environ)
for key in list(env):
    if key.startswith('MTG_'):
        env.pop(key)
env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
           MTG_BPCOMP_CENSUS='1', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1', MTG_FD_ORACLE='1')
with (out / 'batch.out').open('w') as stdout, (out / 'batch.err').open('w') as stderr:
    rc = subprocess.call(['bash', 'scripts/box_lane.sh', '--slots', '2', '--cap-gb', '8', '--',
                          str(binary), '--batch', str(out / 'manifest.json'), '--threads', '2',
                          '--game-log-dir', str(out / 'wins')],
                         cwd=candidate, env=env, stdout=stdout, stderr=stderr)
done = sum((out / 'wins' / (j['name'] + '.wins')).exists() and
           (out / 'wins' / (j['name'] + '.units')).exists() for j in manifest['jobs'])
raw = (out / 'batch.err').read_text()
meta.update(status='COMPLETE' if rc == 0 and done == 880 else 'FAILED', engine_exit=rc,
            complete_jobs=done, fd_lines=[line for line in raw.splitlines() if '[fd-diverge]' in line],
            completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
(out / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
print(json.dumps({'exit': rc, 'complete_jobs': done, 'fd_lines': len(meta['fd_lines'])}), flush=True)
