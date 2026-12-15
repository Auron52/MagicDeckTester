#!/usr/bin/env python3
"""Replay mirror-on original EDF on all six published held-out blocks."""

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
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OUT = S8 / 'edf-mirror-original-six'
BINARY = PROBE / 'build/PGO/mtg'
SOURCE_COMMIT = '0b8259f810d651790dadc1ec8c05a5baab4839bc'
SOURCE_TREE = '11553d2f4f1c09c445d5637aed82efc909ada9bf'
BINARY_SHA = '7f1ab7512b29cc1cf476c67db852a68eac43126b04a52a961b1b3932c6903c92'
BLOCKS = {
    1524000: 'full-complete',
    1525000: 'full-b24-1525000-complete',
    1526000: 'full-b24-1526000-complete',
    1532000: 'full-shipped-1532000-complete',
    1533000: 'full-shipped-1533000-complete',
    1534000: 'full-shipped-1534000-complete',
}
BIG_LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
FLAGS = {
    'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
    'MTG_FD_ORACLE': '1', 'MTG_DUMP_UNITS': '1',
    'MTG_MANA_SOLVER_PLAY_STATS': '1',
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
    row = next(line.split() for line in Path('/proc/meminfo').read_text().splitlines()
               if line.startswith('MemAvailable:'))
    return int(row[1]) / (1024 ** 2)


def make_manifest():
    jobs = []
    hashes = {}
    for seed, archive in BLOCKS.items():
        path = BASE / archive / 'manifest.json'
        hashes[str(seed)] = sha256(path)
        source = json.loads(path.read_text())['jobs']
        selected = [job for job in source
                    if job['name'].startswith('old__EldraziDisplacerFlicker_fresh_c')]
        assert len(selected) == 100, (seed, len(selected))
        chunks = set()
        for job in selected:
            chunk = int(job['name'].rsplit('_c', 1)[1])
            assert chunk not in chunks and 0 <= chunk < 100
            chunks.add(chunk)
            assert job['games'] == 10 and job['seed'] == job['game_index'] == seed + 10 * chunk
            assert job['max_turns'] == 8 and 'depth' not in job and 'budget_ms' not in job
            mirror = dict(job)
            mirror['name'] = f'oldmirror__EldraziDisplacerFlicker_{seed}_c{chunk}'
            mirror['flags'] = dict(job['flags'])
            assert 'MTG_EDF_EMPTY_M2_MIRROR' not in mirror['flags']
            mirror['flags']['MTG_EDF_EMPTY_M2_MIRROR'] = True
            jobs.append(mirror)
        assert chunks == set(range(100))
    assert len(jobs) == 600 and sum(job['games'] for job in jobs) == 6000
    return {'same_seed_inflight': 0, 'jobs': jobs}, hashes


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=PROBE, text=True).strip() == SOURCE_COMMIT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=PROBE, text=True).strip() == SOURCE_TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=PROBE).strip()
    assert (PROBE / 'build/PGO/SRC_TREE').read_text().strip() == SOURCE_TREE
    assert (PROBE / 'build/PGO/TRAINED_ON').read_text().strip() == 'suite'
    assert BINARY.is_file() and sha256(BINARY) == BINARY_SHA and available_gib() >= 32
    workers = len(os.sched_getaffinity(0))
    lock = BIG_LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    manifest, hashes = make_manifest()
    OUT.mkdir()
    (OUT / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    meta = {
        'status': 'RUNNING', 'started_utc': now(), 'source_commit': SOURCE_COMMIT,
        'source_tree': SOURCE_TREE, 'binary_sha256': BINARY_SHA,
        'pgo_trained_on': 'suite',
        'source_manifest_sha256': hashes, 'runner_sha256': sha256(Path(__file__)),
        'blocks': list(BLOCKS), 'jobs': 600, 'games': 6000,
        'workers': workers, 'affinity': sorted(os.sched_getaffinity(0)),
        'rss_cap_gb': 30, 'available_gib_at_start': available_gib(), 'flags': FLAGS,
    }
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(FLAGS)
    env['MTG_RSS_CAP_GB'] = '30'
    command = [str(BINARY), '--batch', str(OUT / 'manifest.json'),
               '--threads', str(workers), '--game-log-dir', str(OUT / 'wins')]
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        engine = subprocess.Popen(command, cwd=PROBE, env=env, stdout=stdout, stderr=stderr)
        meta['engine_pid'] = engine.pid
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', engine.pid, 'workers', workers, 'output', OUT, flush=True)
        rc = engine.wait()
    meta['finished_utc'] = now()
    meta['engine_exit'] = rc
    meta['status'] = 'ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED'
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('engine_exit', rc, 'output', OUT, flush=True)
    assert rc == 0, rc


if __name__ == '__main__':
    main()
