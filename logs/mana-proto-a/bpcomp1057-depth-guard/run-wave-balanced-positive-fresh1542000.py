#!/usr/bin/env python3
"""Run a fresh 69-deck paired population on the bounded A-only wave reserve source."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from collections import Counter
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-bp-wave-balanced-20261216')
PRIOR = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-alpha-bloom-1541000-complete'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/bp-wave-balanced-positive-fresh1542000')
BINARY = SOURCE / 'build/PGO/mtg'
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
COMMIT = 'adeeac97f'
TREE = 'b686d64021ee8da4d445dd80f13f443af61205f5'
FIRST = 1542000
PRIOR_FIRST = 1541000
FLAGS = {
    'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
    'MTG_AUGMENT_HASTE_SPLIT': '1', 'MTG_EDF_EMPTY_M2_MIRROR': '1',
    'MTG_DRAGONSTORM_T1_BLOOM_FRONT': '1', 'MTG_LA_START_ALPHA_PCT': '126',
    'MTG_FD_ORACLE': '1', 'MTG_DUMP_UNITS': '1', 'MTG_RSS_CAP_GB': '30',
    'MTG_AUGMENT_WALK_CUT': '0', 'MTG_BP_WAVE_RESERVE_PCT': '10',
}


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def available_gib():
    row = next(line.split() for line in Path('/proc/meminfo').read_text().splitlines()
               if line.startswith('MemAvailable:'))
    return int(row[1]) / (1024 ** 2)


def manifest():
    source = json.loads((PRIOR / 'manifest.json').read_text())
    assert source['same_seed_inflight'] == 0
    jobs, names = [], set()
    counts = Counter()
    for item in source['jobs']:
        job = dict(item)
        assert job['name'] not in names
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
    commit = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip()
    assert commit.startswith(COMMIT), commit
    tree = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip()
    assert tree == TREE, tree
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    assert (SOURCE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    assert (SOURCE / 'build/PGO/TRAINED_ON').read_text().strip() == 'suite'
    assert available_gib() >= 32
    workers = len(os.sched_getaffinity(0))
    assert workers >= 2
    lock = LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    OUT.mkdir(parents=True)
    target = OUT / 'manifest.json'
    target.write_text(json.dumps(manifest(), indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_commit': commit,
            'source_tree': tree, 'binary_sha256': sha256(BINARY),
            'pgo_trained_on': 'suite', 'prior_manifest_sha256': sha256(PRIOR / 'manifest.json'),
            'manifest_sha256': sha256(target), 'runner_sha256': sha256(Path(__file__)),
            'jobs': 13800, 'games': 138000, 'decks': 69, 'workers': workers,
            'affinity': sorted(os.sched_getaffinity(0)), 'rss_cap_gb': 30,
            'available_gib_at_start': available_gib(), 'flags': FLAGS}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(FLAGS)
    command = [str(BINARY), '--batch', str(target), '--threads', str(workers),
               '--game-log-dir', str(OUT / 'wins')]
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        engine = subprocess.Popen(command, cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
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
