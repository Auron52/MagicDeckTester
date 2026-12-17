#!/usr/bin/env python3
"""Replay every allowance-p50 A-later game (published and fresh 1543000) at exact depth 8 with unlimited budget."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-m2')
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
RUNS = {'published': SCRATCH / 'allowance-p50-published', 'fresh1543000': SCRATCH / 'allowance-p50-fresh1543000'}
PUBLISHED_LATER = [('AccomplishedAlchemist', 1541749), ('EldraziDisplacerFlicker', 1541798)]
OUT = SCRATCH / 'allowance-p50-recover'
BINARY = SOURCE / 'build/Release/mtg'
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
TREE = 'b722b88fbcece24d3a56ba2c78bae40941075f0b'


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
    metas = {}
    later = [('published', deck, seed) for deck, seed in PUBLISHED_LATER]
    for cohort, run in RUNS.items():
        meta = json.loads((run / 'meta.json').read_text())
        assert meta['engine_exit'] == 0 and meta['source_tree'] == TREE
        assert meta['binary_sha256'] == sha256(BINARY)
        metas[cohort] = meta
    fresh = json.loads((RUNS['fresh1543000'] / 'result.json').read_text())
    assert fresh['source_tree'] == TREE
    later += [('fresh1543000', row['deck'], row['seed']) for row in fresh['later']]
    assert metas['published']['flags'] == metas['fresh1543000']['flags']
    prior_meta = metas['fresh1543000']
    jobs = []
    for cohort, deck, seed in later:
        source_jobs = json.loads((RUNS[cohort] / 'manifest.json').read_text())['jobs']
        source = [job for job in source_jobs
                  if job['name'].startswith(f"trial__{deck}_alpha_bloom_c")
                  and job['seed'] <= seed < job['seed'] + job['games']]
        assert len(source) == 1, (cohort, deck, seed)
        job = dict(source[0])
        job['name'] = f"{job['name']}_d8b0_{seed}"
        job['seed'] = job['game_index'] = seed
        job['games'] = 1
        job['depth'] = 8
        job['budget_ms'] = 0
        job['ignore_play_profile'] = True
        jobs.append(job)
    assert len({job['name'] for job in jobs}) == len(jobs)
    lock = LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    flags = dict(prior_meta['flags'])
    # Unlimited-depth replays can use several GiB each (Alchemist has an
    # observed 8 GiB tail). Cap simultaneous games inside the 30 GiB process
    # limit, even on a machine with more CPU slots.
    workers = min(2, len(jobs))
    assert workers > 0
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_commit': prior_meta['source_commit'], 'source_tree': TREE,
            'binary_sha256': prior_meta['binary_sha256'],
            'run_manifest_sha256': {c: m['manifest_sha256'] for c, m in metas.items()},
            'games': [list(x) for x in later],
            'manifest_sha256': sha256(manifest), 'runner_sha256': sha256(Path(__file__)),
            'jobs': len(jobs), 'workers': workers,
            'worker_limit_reason': 'unlimited-depth replay memory isolation',
            'flags': flags}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(flags)
    command = [str(BINARY), '--batch', str(manifest), '--threads', str(workers),
               '--game-log-dir', str(OUT / 'wins')]
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        engine = subprocess.Popen(command, cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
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
