#!/usr/bin/env python3
"""Test whether the original search can recover each fresh A-earlier win at d8/b0."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-bp-wave-balanced-20261216')
FRESH = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/bp-wave-balanced-positive-fresh1542000-complete'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/narrow-original-unlimited-fresh1542000')
BINARY = SOURCE / 'build/PGO/mtg'
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
TREE = 'b686d64021ee8da4d445dd80f13f443af61205f5'


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def jobs_for(rows, source_jobs):
    jobs = []
    for row in rows:
        deck, seed = row['deck'], row['seed']
        matches = [job for job in source_jobs
                   if job['name'].startswith(f'old__{deck}_alpha_bloom_c')
                   and job['seed'] <= seed < job['seed'] + job['games']]
        assert len(matches) == 1, row
        job = dict(matches[0])
        job['name'] += f'_d8b0_{seed}'
        job['seed'] = job['game_index'] = seed
        job['games'] = 1
        job['depth'] = 8
        job['budget_ms'] = 0
        job['ignore_play_profile'] = True
        jobs.append(job)
    assert len(jobs) == len(rows)
    assert len({job['name'] for job in jobs}) == len(jobs)
    return jobs


def run_group(label, jobs, workers, env, meta):
    folder = OUT / label
    folder.mkdir()
    manifest = folder / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    info = {'status': 'RUNNING', 'started_utc': now(), 'jobs': len(jobs),
            'workers': workers, 'manifest_sha256': sha256(manifest),
            'source_tree': TREE, 'binary_sha256': meta['binary_sha256'],
            'flags': meta['flags']}
    (folder / 'meta.json').write_text(json.dumps(info, indent=2) + '\n')
    command = [str(BINARY), '--batch', str(manifest), '--threads', str(workers),
               '--game-log-dir', str(folder / 'wins')]
    with (folder / 'batch.out').open('w') as stdout, (folder / 'batch.err').open('w') as stderr:
        engine = subprocess.Popen(command, cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
        info['engine_pid'] = engine.pid
        (folder / 'meta.json').write_text(json.dumps(info, indent=2) + '\n')
        print(label, 'engine_pid', engine.pid, 'jobs', len(jobs), 'workers', workers, flush=True)
        rc = engine.wait()
    info['finished_utc'] = now()
    info['engine_exit'] = rc
    info['status'] = 'ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED'
    (folder / 'meta.json').write_text(json.dumps(info, indent=2) + '\n')
    print(label, 'engine_exit', rc, flush=True)
    assert rc == 0


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    assert (SOURCE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    assert (SOURCE / 'build/PGO/TRAINED_ON').read_text().strip() == 'suite'
    fresh_meta = json.loads((FRESH / 'meta.json').read_text())
    result = json.loads((FRESH / 'result.json').read_text())
    assert fresh_meta['source_tree'] == result['source_tree'] == TREE
    assert fresh_meta['binary_sha256'] == result['binary_sha256'] == sha256(BINARY)
    earlier = [row for row in result['changes'] if row['delta'] < 0]
    assert len(earlier) == result['earlier'] == 34
    source_jobs = json.loads((FRESH / 'manifest.json').read_text())['jobs']
    groups = {'non_alchemist': [row for row in earlier if row['deck'] != 'AccomplishedAlchemist'],
              'alchemist': [row for row in earlier if row['deck'] == 'AccomplishedAlchemist']}
    assert [len(group) for group in groups.values()] == [28, 6]
    assert len(os.sched_getaffinity(0)) >= 8
    lock = LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    OUT.mkdir(parents=True)
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_commit': fresh_meta['source_commit'], 'source_tree': TREE,
            'binary_sha256': sha256(BINARY),
            'fresh_manifest_sha256': sha256(FRESH / 'manifest.json'),
            'fresh_result_sha256': sha256(FRESH / 'result.json'),
            'runner_sha256': sha256(Path(__file__)),
            'jobs': 34, 'groups': {'non_alchemist': 28, 'alchemist': 6},
            'worker_limit_reason': 'unlimited-depth games can use several GiB each',
            'flags': fresh_meta['flags']}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(meta['flags'])
    for label, rows in groups.items():
        run_group(label, jobs_for(rows, source_jobs), 8 if label == 'non_alchemist' else 2, env, meta)
    meta['finished_utc'] = now()
    meta['status'] = 'ENGINE_COMPLETE'
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('complete', flush=True)


if __name__ == '__main__':
    main()
