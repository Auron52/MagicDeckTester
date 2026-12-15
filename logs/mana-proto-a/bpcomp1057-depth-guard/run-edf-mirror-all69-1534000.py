#!/usr/bin/env python3
"""Replay all 69 trial decks with the isolated EDF empty-pass mirror on."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
PROBE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-edf-m2-mirror')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
PUBLISHED = BASE / 'full-shipped-1534000-complete'
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OUT = S8 / 'edf-mirror-all69-1534000'
BINARY = PROBE / 'build/PGO/mtg'
COMMIT = '0b8259f810d651790dadc1ec8c05a5baab4839bc'
TREE = '11553d2f4f1c09c445d5637aed82efc909ada9bf'
BINARY_SHA = '7f1ab7512b29cc1cf476c67db852a68eac43126b04a52a961b1b3932c6903c92'
MANIFEST_SHA = '801a97342e74300e8e1b65a87356e497d870686af7f11d564ec0abccabc74048'
BIG_LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
SHARED = {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
          'MTG_FD_ORACLE': '1', 'MTG_DUMP_UNITS': '1'}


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


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=PROBE, text=True).strip() == COMMIT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=PROBE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=PROBE).strip()
    assert (PROBE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    assert (PROBE / 'build/PGO/TRAINED_ON').read_text().strip() == 'suite'
    assert sha256(BINARY) == BINARY_SHA
    assert sha256(PUBLISHED / 'manifest.json') == MANIFEST_SHA
    published_meta = json.loads((PUBLISHED / 'meta.json').read_text())
    assert published_meta['status'] == 'COMPLETE' and published_meta['engine_own_exit'] == 0
    assert published_meta['shared_engine_flags'] == {k: SHARED[k] for k in
                                                      ('MTG_BP_DEV_SEQ_ALL', 'MTG_DVS_DEFER_DEPTH_GUARD')}
    assert available_gib() >= 32
    lock = BIG_LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)

    source = json.loads((PUBLISHED / 'manifest.json').read_text())['jobs']
    jobs = []
    for job in source:
        if not job['name'].startswith('trial__'):
            continue
        assert 'MTG_EDF_EMPTY_M2_MIRROR' not in job['flags']
        variant = dict(job)
        variant['flags'] = dict(job['flags'])
        variant['flags']['MTG_EDF_EMPTY_M2_MIRROR'] = True
        jobs.append(variant)
    assert len(jobs) == 6900 and sum(job['games'] for job in jobs) == 69000
    assert len({job['deck'] for job in jobs}) == 69
    assert all(job['games'] == 10 and 1534000 <= job['seed'] < 1535000 for job in jobs)

    workers = len(os.sched_getaffinity(0))
    assert workers > 0
    OUT.mkdir()
    (OUT / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_commit': COMMIT,
            'source_tree': TREE, 'binary_sha256': BINARY_SHA,
            'pgo_src_tree': (PROBE / 'build/PGO/SRC_TREE').read_text().strip(),
            'pgo_trained_on': (PROBE / 'build/PGO/TRAINED_ON').read_text().strip(),
            'published_manifest_sha256': MANIFEST_SHA,
            'published_all_games_sha256': sha256(PUBLISHED / 'all-games.json.gz'),
            'runner_sha256': sha256(Path(__file__)),
            'jobs': len(jobs), 'games': 69000, 'decks': 69,
            'workers': workers, 'affinity': sorted(os.sched_getaffinity(0)), 'rss_cap_gb': 30,
            'available_gib_at_start': available_gib(), 'shared_flags': SHARED,
            'per_job_flag': {'MTG_EDF_EMPTY_M2_MIRROR': True}}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(SHARED)
    env['MTG_RSS_CAP_GB'] = '30'
    command = [str(BINARY), '--batch', str(OUT / 'manifest.json'),
               '--threads', str(workers), '--game-log-dir', str(OUT / 'wins')]
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        engine = subprocess.Popen(command, cwd=PROBE, env=env, stdout=stdout, stderr=stderr)
        meta['engine_pid'] = engine.pid
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', engine.pid, 'output', OUT, flush=True)
        rc = engine.wait()
    meta['finished_utc'] = now()
    meta['engine_exit'] = rc
    meta['status'] = 'ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED'
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('engine_exit', rc, 'output', OUT, flush=True)
    assert rc == 0, rc


if __name__ == '__main__':
    main()
