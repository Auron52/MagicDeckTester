"""Run the exact archived q1 jobs with the comparison-only depth guard enabled.

Normally use after the fresh1059 Alchemist depth-8 recovery run. A pinned
one-worker long-tail profile may overlap via --overlap-profile-pid when memory
headroom is checked explicitly; q1 remains a two-slot small-lane job.
"""

from pathlib import Path
import argparse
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
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--preflight', action='store_true', help='check pins and run-slot readiness without creating output')
parser.add_argument('--overlap-profile-pid', type=int, help='permit the pinned one-worker depth-8 long tail with live memory checks')
args = parser.parse_args()
sha = hashlib.sha256(binary.read_bytes()).hexdigest()
assert sha == 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
source = subprocess.check_output(['git', 'rev-parse', '65b01c460:src'], cwd=candidate, text=True).strip()
assert source == '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
manifest_bytes = (main / 'logs/mana-proto-a/bpcomp1057-q1/manifest.json').read_bytes()
assert hashlib.sha256(manifest_bytes).hexdigest() == '30ee35a5128312f92be8109ce9688d982c93254588c645c6f333c59655248523'
manifest = json.loads(manifest_bytes)
assert len(manifest['jobs']) == 880 and sum(j['games'] for j in manifest['jobs']) == 8800
aa = json.loads((s8 / 'recover1019-f1059b-trial30/meta.json').read_text())
assert aa['status'] in ('RUNNING', 'COMPLETE', 'FAILED')
first = 'trial__AccomplishedAlchemist_1523401_d8b0'
profile = s8 / 'recover1019-f1059b-profile36-1523401/meta.json'
profile_status = json.loads(profile.read_text())['status'] if profile.exists() else None
if profile_status is not None:
    assert profile_status in ('RUNNING', 'COMPLETE', 'FAILED')
needs_profile = aa['status'] != 'RUNNING' and first not in aa.get('results', {})
overlap_ok = False
overlap_rss_gb = None
available_gb = None
if profile_status == 'RUNNING' and args.overlap_profile_pid is not None:
    pid = args.overlap_profile_pid
    assert pid > 0
    cmdline = (Path('/proc') / str(pid) / 'cmdline').read_bytes().replace(b'\0', b' ').decode()
    assert str(s8 / 'mtg-i137-fd') in cmdline and str(s8 / 'recover1019-f1059b-profile36-1523401/manifest.json') in cmdline
    status = (Path('/proc') / str(pid) / 'status').read_text()
    overlap_rss_gb = int(next(line.split()[1] for line in status.splitlines() if line.startswith('VmRSS:'))) / 1048576
    mem = Path('/proc/meminfo').read_text()
    available_gb = int(next(line.split()[1] for line in mem.splitlines() if line.startswith('MemAvailable:'))) / 1048576
    # The prior exact q1 peaked at 2.1 GiB on two workers. Admit only while the
    # long-tail replay is early and free memory can cover q1's full 16 GiB cap.
    overlap_ok = overlap_rss_gb <= 4 and available_gb >= 30
allowed = (aa['status'] != 'RUNNING' and (not needs_profile or profile_status in ('COMPLETE', 'FAILED') or overlap_ok)
           and not out.exists())
print(json.dumps({'launch_allowed': allowed, 'aa_status': aa['status'],
                  'aa_first_seed_complete': first in aa.get('results', {}),
                  'profile_status': profile_status, 'overlap_ok': overlap_ok,
                  'overlap_rss_gb': overlap_rss_gb, 'mem_available_gb': available_gb,
                  'output': str(out)}), flush=True)
if args.preflight:
    raise SystemExit(0)
if not allowed:
    raise SystemExit('Refusing q1: recovery/profile run is active or owed, or output exists')
out.mkdir(exist_ok=False)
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
