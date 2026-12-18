#!/usr/bin/env python3
"""Replay every A-later game of the inner3 held-out runs (worse-deck re-measure and full-suite paired blocks) at exact
depth 8 with unlimited budget on the inner3 binary, in ONE pooled batch on the big slot (claude_box.lock).
Workers: at most 6 under one 30 GiB process cap (the 8-worker lsplit replay was killed at its cap; d8 b0 games can each
reach several GiB). argv: result dirs (each holding the checker's result.json) paired with scratch run dirs, as
<result_dir>=<run_dir>."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
import sys
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-inner')
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
BINARY = SCRATCH / 'inner/mtg.inner3'
BINARY_SHA = 'be0bf811a47cf3ddbfe4e09a0e1c9e6c5f505329a8e52654de32531bbb1a3a43'
OUT = SCRATCH / 'inner3-heldout-recover'
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main(pairs):
    assert not OUT.exists(), OUT
    assert sha256(BINARY) == BINARY_SHA
    lock = LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    jobs, games, flags = [], [], None
    for pair in pairs:
        result_dir, run_dir = (Path(x) for x in pair.split('='))
        meta = json.loads((run_dir / 'meta.json').read_text())
        assert meta['engine_exit'] == 0 and meta['binary_sha256'] == BINARY_SHA
        assert flags is None or flags == meta['flags']
        flags = meta['flags']
        result = json.loads((result_dir / 'result.json').read_text())
        assert result['manifest_sha256'] == meta['manifest_sha256']
        source_jobs = json.loads((run_dir / 'manifest.json').read_text())['jobs']
        for c in result['changes']:
            if c['delta'] <= 0:
                continue
            src = [j for j in source_jobs if j['name'].startswith(f"k{c['block']}__trial__{c['deck']}_alpha_bloom_c")
                   and j['seed'] <= c['seed'] < j['seed'] + j['games']]
            assert len(src) == 1, c
            job = json.loads(json.dumps(src[0]))
            job['name'] = f"{job['name']}_d8b0_{c['seed']}"
            job['seed'] = job['game_index'] = c['seed']
            job.update(games=1, depth=8, budget_ms=0, ignore_play_profile=True)
            jobs.append(job)
            games.append(c)
    assert len({j['name'] for j in jobs}) == len(jobs)
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    flags = dict(flags)
    flags['MTG_RSS_CAP_GB'] = '30'
    workers = max(1, min(6, len(jobs)))
    meta = {'status': 'RUNNING', 'started_utc': now(), 'binary_sha256': BINARY_SHA, 'games': games,
            'manifest_sha256': sha256(manifest), 'runner_sha256': sha256(Path(__file__)), 'jobs': len(jobs),
            'workers': workers, 'worker_limit_reason': 'unlimited-depth replay memory', 'flags': flags}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    if not jobs:
        meta.update(status='ENGINE_COMPLETE', engine_exit=0, finished_utc=now())
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        return
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(flags)
    with (OUT / 'batch.out').open('w') as so, (OUT / 'batch.err').open('w') as se:
        engine = subprocess.Popen([str(BINARY), '--batch', str(manifest), '--threads', str(workers),
                                   '--game-log-dir', str(OUT / 'wins')], cwd=SOURCE, env=env, stdout=so, stderr=se)
        meta['engine_pid'] = engine.pid
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', engine.pid, 'jobs', len(jobs), flush=True)
        rc = engine.wait()
    meta.update(finished_utc=now(), engine_exit=rc, status='ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED')
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('engine_exit', rc, flush=True)


if __name__ == '__main__':
    main(sys.argv[1:])
