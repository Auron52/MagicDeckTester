#!/usr/bin/env python3
"""Two fresh paired held-out blocks for EVERY deck (USER 2026-12-17: add seeds to pool per-deck averages; play
settings), and the first same-batch CPU/units figure for the whole suite. Inner-node pass de29bf40c (HEAD:src ff1271701dd2), A-added allowance at 100%.

Blocks 1550000 and 1551000 x all 69 decks, BOTH
arms (old__ original, trial__ A) in ONE pooled batch on the same binary, so CPU and units are same-source and
same-batch. The jobs are the 1542000 paired manifest's jobs for those decks, shifted per block; names carry a
k<block>__ prefix. Flags are exactly the allowance population screens' with MTG_AUG_ALLOWANCE_PCT=100."""

import datetime
import fcntl
import hashlib
import json
import os
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-inner')
BASE = HERE.parent / 'bp-wave-balanced-positive-fresh1542000-complete'
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
FLAGS_FROM = SCRATCH / 'allowance-p50-published/meta.json'
LOCK = Path('/workspaces/MagicDeckTester/build/scratch/claude_box.lock')
BINARY = SCRATCH / 'inner/mtg.inner3'
BINARY_SHA = 'be0bf811a47cf3ddbfe4e09a0e1c9e6c5f505329a8e52654de32531bbb1a3a43'
TREE = 'ff1271701dd24d82a491174de9bcefbc3b576552'
OUT = SCRATCH / 'inner3-paired-full'
BLOCKS = (1550000, 1551000)
DECKS = None  # every deck in the paired manifest


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def deck_of(name):
    return name.rsplit('__', 1)[1].rsplit('_alpha_bloom_c', 1)[0]


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=SOURCE).strip()
    assert sha(BINARY) == BINARY_SHA
    lock = LOCK.open('a+')
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    base = json.loads((BASE / 'manifest.json').read_text())['jobs']
    decks = sorted({deck_of(j['name']) for j in base})
    assert len(decks) == 69 and len(base) == 2 * 100 * len(decks), len(base)
    jobs = []
    for block in BLOCKS:
        for job in base:
            assert job['seed'] == job['game_index'] and 1542000 <= job['seed'] < 1543000
            job = json.loads(json.dumps(job))
            job['seed'] += block - 1542000
            job['game_index'] += block - 1542000
            job['name'] = f'k{block}__' + job['name']
            jobs.append(job)
    # Expensive decks first (per-deck trial CPU of the four-cohort inner3 screen) so the tail is short.
    cost = {}
    for line in (HERE / 'inner3_p100_pooled/batch.out').read_text().splitlines():
        if ': played=' in line and ' cpu=' in line:
            cost[deck_of(line.split(':', 1)[0])] = cost.get(deck_of(line.split(':', 1)[0]), 0) + int(line.rsplit('cpu=', 1)[1].split()[0])
    jobs.sort(key=lambda j: -cost[deck_of(j['name'])])
    assert len({j['name'] for j in jobs}) == len(jobs) == len(BLOCKS) * 2 * 100 * len(decks)
    games = sum(j['games'] for j in jobs)
    flags = json.loads(FLAGS_FROM.read_text())['flags']
    assert flags['MTG_AUG_ALLOWANCE'] == '1'
    flags['MTG_AUG_ALLOWANCE_PCT'] = '100'
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    workers = len(os.sched_getaffinity(0))
    env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
    env.update(flags)
    meta = {'status': 'RUNNING', 'started_utc': now(),
            'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=SOURCE, text=True).strip(),
            'source_tree': TREE, 'binary': str(BINARY), 'binary_sha256': BINARY_SHA,
            'base_manifest_sha256': sha(BASE / 'manifest.json'), 'manifest_sha256': sha(manifest),
            'runner_sha256': sha(Path(__file__)), 'blocks': BLOCKS, 'decks': decks, 'jobs': len(jobs),
            'games': games, 'workers': workers, 'flags': flags}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    with (OUT / 'batch.out').open('w') as so, (OUT / 'batch.err').open('w') as se:
        proc = subprocess.Popen([str(BINARY), '--batch', str(manifest), '--threads', str(workers),
                                 '--game-log-dir', str(OUT / 'wins')], cwd=SOURCE, env=env, stdout=so, stderr=se)
        meta['engine_pid'] = proc.pid
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print('engine_pid', proc.pid, 'workers', workers, flush=True)
        rc = proc.wait()
    meta.update(engine_exit=rc, status='ENGINE_COMPLETE' if rc == 0 else 'ENGINE_FAILED', finished_utc=now())
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print('engine_exit', rc, flush=True)
    assert rc == 0


if __name__ == '__main__':
    main()
