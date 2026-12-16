#!/usr/bin/env python3
"""Replay all 69 fresh-block A decks with A-only wave reservation."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-walk-cut-20261216')
PUBLISHED = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-alpha-bloom-1541000-complete'
OUT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/bp-wave-reserve-all69-1541000')
BINARY = SOURCE / 'build/PGO/mtg'
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
COMMIT = 'fda797e18'
TREE = 'c487df17cbcaa82ba88804ce6c28a3118e592998'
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
    lock = LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    source = json.loads((PUBLISHED / 'manifest.json').read_text())
    assert source['same_seed_inflight'] == 0
    jobs = [job for job in source['jobs'] if job['name'].startswith('trial__')]
    assert len(jobs) == 6900 and sum(job['games'] for job in jobs) == 69000
    assert len({job['deck'] for job in jobs}) == 69
    assert all(job['games'] == 10 and 1541000 <= job['seed'] < 1542000 for job in jobs)
    workers = len(os.sched_getaffinity(0))
    assert workers >= 2
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_commit': commit,
            'source_tree': tree, 'binary_sha256': sha256(BINARY),
            'pgo_trained_on': 'suite', 'manifest_sha256': sha256(manifest),
            'published_manifest_sha256': sha256(PUBLISHED / 'manifest.json'),
            'published_all_games_sha256': sha256(PUBLISHED / 'all-games.json.gz'),
            'runner_sha256': sha256(Path(__file__)), 'flags': FLAGS,
            'jobs': len(jobs), 'games': 69000, 'decks': 69, 'workers': workers,
            'affinity': sorted(os.sched_getaffinity(0)), 'rss_cap_gb': 30,
            'available_gib_at_start': available_gib()}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(FLAGS)
    command = [str(BINARY), '--batch', str(manifest), '--threads', str(workers),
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
