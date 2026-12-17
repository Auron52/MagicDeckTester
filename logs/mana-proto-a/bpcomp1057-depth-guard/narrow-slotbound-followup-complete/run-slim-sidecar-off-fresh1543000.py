#!/usr/bin/env python3
"""Sidecar-OFF A arm (trial__ jobs only) of the fresh 1543000 block, slim binary be7f67573.

Attributes the held-out outcome changes between prior A and the sidecar. Original:

One pooled batch: the 1542000 paired manifest (old__ original, trial__ A) shifted to seeds/game indices
1543000..1543999, run once on the slim Release binary with MTG_MANA_COMPOUND_SIDECAR=1 and the passing
flags. The sidecar requires augment generation, so it is inert in old__ jobs (augment off per job)."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-sidecar-slim')
BASE = HERE.parent / 'bp-wave-balanced-positive-fresh1542000-complete'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/slim-sidecar-off-fresh1543000')
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
BINARY = SOURCE / 'build/Release/mtg'
TREE = '5d68a43dfaac9d03e07a31eb0f6b735992ea86f1'
SHIFT = 1000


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
    jobs = json.loads((BASE / 'manifest.json').read_text())['jobs']
    assert len(jobs) == 13800
    for job in jobs:
        assert job['seed'] == job['game_index'] and 1542000 <= job['seed'] < 1543000
        job['seed'] += SHIFT
        job['game_index'] += SHIFT
    assert sum(j['games'] for j in jobs) == 138000
    jobs = [j for j in jobs if j['name'].startswith('trial__')]
    assert len(jobs) == 6900
    workers = len(os.sched_getaffinity(0))
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    flags = json.loads((BASE / 'meta.json').read_text())['flags']
    flags.update(MTG_RSS_CAP_GB='30', MTG_BP_DEPTH='1', MTG_MANA_COMPOUND_SIDECAR='0')
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': TREE, 'binary': str(BINARY), 'binary_sha256': sha(BINARY),
            'base_manifest_sha256': sha(BASE / 'manifest.json'), 'manifest_sha256': sha(manifest),
            'runner_sha256': sha(Path(__file__)), 'first_seed': 1543000, 'jobs': len(jobs), 'games': 69000, 'arm': 'off',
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
