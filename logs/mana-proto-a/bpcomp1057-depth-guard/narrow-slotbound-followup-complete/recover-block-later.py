#!/usr/bin/env python3
"""Replay every A-later game of an extra paired block (argv[1]) at exact depth 8 with unlimited budget, through the
small-job lane (no big-slot lock). The allowance and leak fixes are inert at unlimited budget, so this holds for every
allowance candidate built on b722b88fbcec."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-m2')
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
import sys
FIRST = int(sys.argv[1])
RUN = SCRATCH / f'allowance-p50-block{FIRST}'
OUT = SCRATCH / f'allowance-p50-block{FIRST}-recover'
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
    prior_meta = json.loads((RUN / 'meta.json').read_text())
    result = json.loads((RUN / 'result.json').read_text())
    assert prior_meta['engine_exit'] == 0 and prior_meta['source_tree'] == result['source_tree'] == TREE
    assert prior_meta['binary_sha256'] == sha256(BINARY)
    later = [('block', row['deck'], row['seed']) for row in result['changes'] if row['delta'] > 0]
    assert len(later) == result['later_or_lost']
    metas = {'block': prior_meta}
    RUNS = {'block': RUN}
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
