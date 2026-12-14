#!/usr/bin/env python3
"""Frozen-i137 A-only d8/b0 replay of one fresh1059 Alchemist later seed.

Usage: recover-frozen-other-aa.py [--preflight] [--cap-gb N] SEED
Seed 1523401 has its own profiled run; this runner covers the other five.
"""

import argparse
import copy
import datetime
import gzip
import hashlib
import json
import os
import re
import subprocess
from pathlib import Path


ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
FRESH = ROOT / 'logs/mana-proto-a/fresh1059-complete'
PRIOR = FRESH / 'recover/f1059b-trial30'
BINARY = S8 / 'mtg-i137-fd'
BINARY_SHA = '9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af'
SOURCE_TREE = 'af72a96edba169359c4d9b0ca5653be1109c6c9a'
PRIOR_MANIFEST_SHA = '0838569a4972ca5bd0f71953eca2873085c1178a228b9625d3e02e1f1d8fadf2'
SEEDS = (1523453, 1523669, 1523850, 1523885, 1523948)


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def preflight(seed, cap_gb):
    assert seed in SEEDS and 1 <= cap_gb <= 36
    assert sha256(BINARY) == BINARY_SHA and sha256(PRIOR / 'manifest.json') == PRIOR_MANIFEST_SHA
    source = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=ROOT, text=True).strip()
    assert source == SOURCE_TREE
    prior_meta = json.loads((PRIOR / 'meta.json').read_text())
    assert prior_meta['status'] == 'FAILED' and prior_meta['engine_own_exit'] == 137
    assert prior_meta['binary_sha256'] == BINARY_SHA
    assert not prior_meta['results'], 'prior attempt already completed a seed'
    with gzip.open(FRESH / 'all-games.json.gz', 'rt') as f:
        play = json.load(f)['AccomplishedAlchemist']
    old = play['old'][str(seed)]
    trial = play['trial'][str(seed)]
    assert 0 < int(old['wt']) < int(trial['wt'])
    job = next(j for j in json.loads((PRIOR / 'manifest.json').read_text())['jobs']
               if j['name'] == f'trial__AccomplishedAlchemist_{seed}_d8b0')
    assert job['seed'] == job['game_index'] == seed and job['games'] == 1
    assert job['depth'] == 8 and job['budget_ms'] == 0 and job['ignore_play_profile'] is True
    job = copy.deepcopy(job)
    dest = S8 / f'recover1019-f1059b-other-{seed}-cap{cap_gb}'
    assert not dest.exists(), f'output exists: {dest}'
    meminfo = Path('/proc/meminfo').read_text()
    available_gb = int(next(line.split()[1] for line in meminfo.splitlines()
                            if line.startswith('MemAvailable:'))) / 1048576
    assert available_gb >= cap_gb + 4, f'insufficient memory headroom: {available_gb:.2f} GiB available'
    return old, trial, job, dest, available_gb


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--preflight', action='store_true')
    p.add_argument('--cap-gb', type=int, default=4)
    p.add_argument('seed', type=int)
    a = p.parse_args()
    old, trial, job, dest, available_gb = preflight(a.seed, a.cap_gb)
    print(json.dumps({'seed': a.seed, 'old_play_wt': old['wt'], 'A_play_wt': trial['wt'],
                      'output': str(dest), 'cap_gb': a.cap_gb,
                      'mem_available_gb': available_gb,
                      'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE}), flush=True)
    if a.preflight:
        return

    dest.mkdir(exist_ok=False)
    (dest / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'seed': a.seed,
            'binary': str(BINARY), 'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
            'prior_manifest_sha256': PRIOR_MANIFEST_SHA, 'play_old_wt': int(old['wt']),
            'play_A_wt': int(trial['wt']), 'rss_cap_gb': a.cap_gb,
            'preflight_mem_available_gb': available_gb, 'workers': 1,
            'scope': 'frozen i137 A-only d8/unlimited recovery of fresh1059 later AA seed'}
    (dest / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = dict(os.environ)
    for key in list(env):
        if key.startswith('MTG_'):
            env.pop(key)
    env.update(MTG_FD_ORACLE='1', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
    cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', str(a.cap_gb), '--',
           str(BINARY), '--batch', str(dest / 'manifest.json'), '--threads', '1',
           '--game-log-dir', str(dest / 'wins'), '--game-trace-dir', str(dest / 'traces')]
    with (dest / 'batch.out').open('w') as out, (dest / 'batch.err').open('w') as err:
        rc = subprocess.call(cmd, cwd=ROOT, env=env, stdout=out, stderr=err)
    win = dest / 'wins' / (job['name'] + '.wins')
    units = dest / 'wins' / (job['name'] + '.units')
    assert win.exists() == units.exists(), 'partial win/unit pair'
    result = None
    if win.exists():
        w, u = win.read_text().split(), units.read_text().split()
        assert int(w[0]) == int(u[0]) == a.seed
        result = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
    err = (dest / 'batch.err').read_text()
    meta.update(status='COMPLETE' if rc == 0 and result is not None else 'FAILED',
                engine_own_exit=rc, result=result,
                recovered=(0 < result['wt'] <= int(old['wt'])) if result else None,
                cli_banners=len(re.findall(r'depth=8 budget=0ms source=cli', err)),
                fd_lines=[line for line in err.splitlines() if '[fd-diverge]' in line],
                completed_utc=utcnow())
    (dest / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'exit': rc, 'result': result, 'recovered': meta['recovered'],
                      'FD': len(meta['fd_lines'])}), flush=True)


if __name__ == '__main__':
    main()
