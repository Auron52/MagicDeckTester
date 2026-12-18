#!/usr/bin/env python3
"""Leak-fix build fix8 (4fe8cad46, HEAD:src 04cc116d5739; allowance leaks 1-5 fixed) at 50%: trial__ (A) jobs of all
four held-out cohorts (published 1541000, 1543000, 1544000, 1545000) in ONE pooled batch. Job names carry a
k<cohort>__ prefix; old__ arms are reused from the cohorts' archived/paired runs."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-fix8')
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
BINARY = SOURCE / 'build/Release/mtg'
TREE = '04cc116d57395b9caf14976d2bde84c679f38e12'
OUT = SCRATCH / 'fix8-p50-pooled'
COHORTS = {
    '1541000': ROOT / 'full-alpha-bloom-1541000-complete/manifest.json',
    '1543000': HERE / 'fresh1543000_slim_sidecar/block/manifest.json',
    '1544000': SCRATCH / 'allowance-p50-block1544000/manifest.json',
    '1545000': SCRATCH / 'allowance-p50-block1545000/manifest.json',
}
FLAGS_FROM = SCRATCH / 'allowance-p50-published/meta.json'


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    lock = LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    jobs = []
    for cohort, path in COHORTS.items():
        trial = [j for j in json.loads(path.read_text())['jobs'] if j['name'].startswith('trial__')]
        assert len(trial) == 6900 and sum(j['games'] for j in trial) == 69000, cohort
        assert min(j['seed'] for j in trial) == int(cohort), cohort
        for job in trial:
            job = dict(job)
            job['name'] = f'k{cohort}__' + job['name']
            jobs.append(job)
    assert len({j['name'] for j in jobs}) == len(jobs) == 27600
    flags = json.loads(FLAGS_FROM.read_text())['flags']
    assert flags['MTG_AUG_ALLOWANCE'] == '1' and flags['MTG_AUG_ALLOWANCE_PCT'] == '50'
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    workers = len(os.sched_getaffinity(0))
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': TREE, 'binary': str(BINARY), 'binary_sha256': sha(BINARY),
            'cohort_manifest_sha256': {c: sha(p) for c, p in COHORTS.items()}, 'manifest_sha256': sha(manifest),
            'runner_sha256': sha(Path(__file__)), 'jobs': len(jobs), 'games': 276000,
            'workers': workers, 'flags': flags}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    with (OUT / 'batch.out').open('w') as so, (OUT / 'batch.err').open('w') as se:
        proc = subprocess.Popen([str(BINARY), '--batch', str(manifest), '--threads', str(workers),
                                 '--game-log-dir', str(OUT / 'wins')], cwd=SOURCE, env=env, stdout=so, stderr=se)
        meta['engine_pid'] = proc.pid
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', proc.pid, 'workers', workers, flush=True)
        rc = proc.wait()
    meta.update(engine_exit=rc, status='ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED', finished_utc=now())
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('engine_exit', rc, flush=True)
    assert rc == 0


if __name__ == '__main__':
    main()
