#!/usr/bin/env python3
"""Replay every fresh A-later/lost game at exact depth 8 and budget 0."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from pathlib import Path

PROBE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-la-alpha')
SOURCE = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/full-alpha-bloom-1541000')
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/full-alpha-bloom-1541000-recover')
BINARY = PROBE / 'build/PGO/mtg'
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
TREE = 'db5b06c86ba40786de0cadf1bd2b15f2a6492774'
BINARY_SHA = '83a3cfa12ac0b1be0d77e1e06829033dd8d0be4a0a9e4e253de229f8f1343e39'


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    prior_meta = json.loads((SOURCE / 'meta.json').read_text())
    result = json.loads((SOURCE / 'result.json').read_text())
    assert prior_meta['status'] == 'ENGINE_COMPLETE' and result['status'] == 'COMPLETE'
    assert prior_meta['source_tree'] == result['source_tree'] == TREE
    assert prior_meta['binary_sha256'] == result['binary_sha256'] == sha256(BINARY) == BINARY_SHA
    assert (PROBE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    later = [row for row in result['changes'] if row['delta'] > 0]
    assert len(later) == result['later_or_lost']
    source_jobs = json.loads((SOURCE / 'manifest.json').read_text())['jobs']
    jobs = []
    for changed in later:
        source = [job for job in source_jobs
                  if job['name'].startswith(f"trial__{changed['deck']}_alpha_bloom_c")
                  and job['seed'] <= changed['seed'] < job['seed'] + job['games']]
        assert len(source) == 1, changed
        job = dict(source[0])
        job['name'] = f"{job['name']}_d8b0_{changed['seed']}"
        job['seed'] = job['game_index'] = changed['seed']
        job['games'] = 1
        job['depth'] = 8
        job['budget_ms'] = 0
        job['ignore_play_profile'] = True
        jobs.append(job)
    assert len({job['name'] for job in jobs}) == len(jobs)
    lock = LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    OUT.mkdir(parents=True)
    (OUT / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    flags = dict(prior_meta['flags'])
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_tree': TREE, 'binary_sha256': BINARY_SHA,
            'fresh_manifest_sha256': prior_meta['manifest_sha256'],
            'manifest_sha256': sha256(OUT / 'manifest.json'),
            'runner_sha256': sha256(Path(__file__)),
            'jobs': len(jobs), 'workers': len(os.sched_getaffinity(0)), 'flags': flags}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(flags)
    command = [str(BINARY), '--batch', str(OUT / 'manifest.json'),
               '--threads', str(meta['workers']), '--game-log-dir', str(OUT / 'wins')]
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        engine = subprocess.Popen(command, cwd=PROBE, env=env, stdout=stdout, stderr=stderr)
        meta['engine_pid'] = engine.pid
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', engine.pid, 'jobs', len(jobs), flush=True)
        rc = engine.wait()
    meta['finished_utc'] = now()
    meta['engine_exit'] = rc
    meta['status'] = 'ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED'
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('engine_exit', rc, flush=True)
    assert rc == 0


if __name__ == '__main__':
    main()
