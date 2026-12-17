#!/usr/bin/env python3
"""Extra paired held-out blocks for pooling per-deck averages (USER 2026-12-17), A-added allowance at 50%
(main-2 scoped, 8b5be3187, HEAD:src b722b88fbcec).

One pooled batch per block: the 1542000 paired manifest (old__ original, trial__ A) shifted to seeds
FIRST..FIRST+999 (argv[1]), at play settings, with exactly the flags of the allowance population screens.
The sidecar and the allowance require augment generation, so both are inert in old__ jobs; the old__ arm is
reusable for later A candidates."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-m2')
BASE = HERE.parent / 'bp-wave-balanced-positive-fresh1542000-complete'
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
FLAGS_FROM = SCRATCH / 'allowance-p50-published/meta.json'
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
BINARY = SOURCE / 'build/Release/mtg'
TREE = 'b722b88fbcece24d3a56ba2c78bae40941075f0b'


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main(first):
    assert first >= 1544000 and first % 1000 == 0
    SHIFT = first - 1542000
    OUT = SCRATCH / f'allowance-p50-block{first}'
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
    workers = len(os.sched_getaffinity(0))
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    flags = json.loads(FLAGS_FROM.read_text())['flags']
    assert flags['MTG_AUG_ALLOWANCE'] == '1' and flags['MTG_AUG_ALLOWANCE_PCT'] == '50'
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': TREE, 'binary': str(BINARY), 'binary_sha256': sha(BINARY),
            'base_manifest_sha256': sha(BASE / 'manifest.json'), 'manifest_sha256': sha(manifest),
            'runner_sha256': sha(Path(__file__)), 'first_seed': first, 'jobs': len(jobs), 'games': 138000,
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
    main(int(sys.argv[1]))
