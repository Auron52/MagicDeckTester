#!/usr/bin/env python3
"""Run a fresh 69-deck paired population on the alpha/Bloom candidate."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from collections import Counter
from pathlib import Path

REVIEW = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = REVIEW / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-candidate-combined-1536000-complete'
PROBE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-la-alpha')
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/full-alpha-bloom-1541000')
BINARY = PROBE / 'build/PGO/mtg'
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
SOURCE_COMMIT = '6385e446becd8dfa24af8f2266355c8d00fdb6f3'
SOURCE_TREE = 'db5b06c86ba40786de0cadf1bd2b15f2a6492774'
BINARY_SHA256 = '83a3cfa12ac0b1be0d77e1e06829033dd8d0be4a0a9e4e253de229f8f1343e39'
FIRST = 1541000
PRIOR_FIRST = 1536000
FLAGS = {
    'MTG_BP_DEV_SEQ_ALL': '1',
    'MTG_DVS_DEFER_DEPTH_GUARD': '1',
    'MTG_AUGMENT_HASTE_SPLIT': '1',
    'MTG_EDF_EMPTY_M2_MIRROR': '1',
    'MTG_DRAGONSTORM_T1_BLOOM_FRONT': '1',
    'MTG_LA_START_ALPHA_PCT': '126',
    'MTG_FD_ORACLE': '1',
    'MTG_DUMP_UNITS': '1',
    'MTG_RSS_CAP_GB': '30',
}


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def available_gib():
    for line in Path('/proc/meminfo').read_text().splitlines():
        if line.startswith('MemAvailable:'):
            return int(line.split()[1]) / (1024 ** 2)
    raise AssertionError('MemAvailable missing')


def manifest():
    source = json.loads((SOURCE / 'manifest.json').read_text())
    assert source['same_seed_inflight'] == 0
    jobs = []
    names = set()
    counts = Counter()
    for item in source['jobs']:
        job = dict(item)
        job['name'] = item['name'].replace('_hasteship_c', '_alpha_bloom_c')
        assert job['name'] != item['name'] and job['name'] not in names
        names.add(job['name'])
        job['seed'] = item['seed'] + FIRST - PRIOR_FIRST
        job['game_index'] = item['game_index'] + FIRST - PRIOR_FIRST
        assert job['seed'] == job['game_index']
        assert FIRST <= job['seed'] <= FIRST + 990 and job['games'] == 10
        arm = job['name'].split('__', 1)[0]
        assert arm in ('old', 'trial')
        counts[(arm, job['deck'])] += 1
        jobs.append(job)
    assert len(jobs) == 13800 and sum(job['games'] for job in jobs) == 138000
    assert len(counts) == 138 and all(count == 100 for count in counts.values())
    return {'same_seed_inflight': 0, 'jobs': jobs}


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=PROBE, text=True).strip() == SOURCE_COMMIT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=PROBE, text=True).strip() == SOURCE_TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=PROBE).strip()
    assert (PROBE / 'build/PGO/SRC_TREE').read_text().strip() == SOURCE_TREE
    assert sha256(BINARY) == BINARY_SHA256
    prior_meta = json.loads((SOURCE / 'meta.json').read_text())
    for relative, expected in prior_meta['inputs'].items():
        assert sha256(PROBE / relative) == expected, relative
    assert available_gib() >= 32, available_gib()
    workers = len(os.sched_getaffinity(0))
    assert workers >= 2
    lock = LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    OUT.mkdir(parents=True)
    (OUT / 'manifest.json').write_text(json.dumps(manifest(), indent=2) + '\n')
    meta = {
        'status': 'RUNNING', 'started_utc': now(), 'source_commit': SOURCE_COMMIT,
        'source_tree': SOURCE_TREE, 'binary_sha256': BINARY_SHA256,
        'prior_manifest_sha256': sha256(SOURCE / 'manifest.json'),
        'manifest_sha256': sha256(OUT / 'manifest.json'),
        'runner_sha256': sha256(Path(__file__)),
        'input_sha256': prior_meta['inputs'], 'first_seed': FIRST,
        'jobs': 13800, 'games': 138000, 'decks': 69, 'workers': workers,
        'available_gib_at_start': available_gib(), 'flags': FLAGS,
    }
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(FLAGS)
    command = [str(BINARY), '--batch', str(OUT / 'manifest.json'),
               '--threads', str(workers), '--game-log-dir', str(OUT / 'wins')]
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        engine = subprocess.Popen(command, cwd=PROBE, env=env, stdout=stdout, stderr=stderr)
        meta['engine_pid'] = engine.pid
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', engine.pid, 'workers', workers, 'out', OUT, flush=True)
        rc = engine.wait()
    meta['finished_utc'] = now()
    meta['engine_exit'] = rc
    meta['status'] = 'ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED'
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('engine_exit', rc, flush=True)
    assert rc == 0


if __name__ == '__main__':
    main()
