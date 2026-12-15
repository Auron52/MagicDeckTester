#!/usr/bin/env python3
"""Replay the sixth-block original EDF arm with the mirror enabled."""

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
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/edf-mirror-original-edf-1534000')
BINARY = PROBE / 'build/PGO/mtg'
COMMIT = '0b8259f810d651790dadc1ec8c05a5baab4839bc'
TREE = '11553d2f4f1c09c445d5637aed82efc909ada9bf'
BINARY_SHA = '7f1ab7512b29cc1cf476c67db852a68eac43126b04a52a961b1b3932c6903c92'
MANIFEST_SHA = '801a97342e74300e8e1b65a87356e497d870686af7f11d564ec0abccabc74048'
SHARED = {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
          'MTG_FD_ORACLE': '1', 'MTG_DUMP_UNITS': '1',
          'MTG_MANA_SOLVER_PLAY_STATS': '1'}


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=PROBE, text=True).strip() == COMMIT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=PROBE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=PROBE).strip()
    assert (PROBE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    assert (PROBE / 'build/PGO/TRAINED_ON').read_text().strip() == 'suite'
    assert sha256(BINARY) == BINARY_SHA
    assert sha256(PUBLISHED / 'manifest.json') == MANIFEST_SHA
    source = json.loads((PUBLISHED / 'manifest.json').read_text())['jobs']
    jobs = []
    for job in source:
        if not job['name'].startswith('old__EldraziDisplacerFlicker_'):
            continue
        variant = dict(job)
        variant['flags'] = dict(job['flags'])
        assert 'MTG_EDF_EMPTY_M2_MIRROR' not in variant['flags']
        variant['flags']['MTG_EDF_EMPTY_M2_MIRROR'] = True
        jobs.append(variant)
    assert len(jobs) == 100 and sum(job['games'] for job in jobs) == 1000
    assert all(Path(job['deck']).stem == 'Eldrazi Displacer Flicker' and job['games'] == 10 for job in jobs)
    assert int(next(line.split()[1] for line in Path('/proc/meminfo').read_text().splitlines()
                    if line.startswith('MemAvailable:'))) / 1024 ** 2 >= 32
    lock = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock').open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    workers = len(os.sched_getaffinity(0))
    OUT.mkdir()
    (OUT / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_commit': COMMIT,
            'source_tree': TREE, 'binary_sha256': BINARY_SHA, 'pgo_trained_on': 'suite',
            'published_manifest_sha256': MANIFEST_SHA,
            'published_all_games_sha256': sha256(PUBLISHED / 'all-games.json.gz'),
            'runner_sha256': sha256(Path(__file__)), 'jobs': 100, 'games': 1000,
            'workers': workers, 'rss_cap_gb': 30, 'shared_flags': SHARED,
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
    meta.update(status='ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED',
                finished_utc=now(), engine_exit=rc)
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('engine_exit', rc, 'output', OUT, flush=True)
    assert rc == 0


if __name__ == '__main__':
    main()
