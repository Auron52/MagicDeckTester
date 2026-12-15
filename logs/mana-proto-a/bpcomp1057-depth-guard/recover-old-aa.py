#!/usr/bin/env python3
"""Candidate A-only d8/b0 replay of one older fresh1059 Alchemist later seed.

Usage: recover-old-aa.py [--preflight] [--cap-gb N] [--mem-budget-mb 8192] SEED
The archived candidate play replay is the exact job template and threshold.
"""

import argparse
import copy
import datetime
import hashlib
import json
import os
import re
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
CANDIDATE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
PLAY = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/old-aa1059-play'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
PLAY_MANIFEST_SHA = '624b91dc551d62725ce2abfbf4cbfc1c0e051188cf74fa0b1501a620c705c114'
SEEDS = (1523401, 1523453, 1523669, 1523850, 1523885, 1523948)


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def preflight(seed, cap_gb, mem_budget_mb):
    assert seed in SEEDS and 1 <= cap_gb <= 36
    assert mem_budget_mb in (None, 8192), 'only the verified 8 GiB cache-budget control is supported'
    assert sha256(BINARY) == BINARY_SHA and sha256(PLAY / 'manifest.json') == PLAY_MANIFEST_SHA
    source = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip()
    assert source == SOURCE_TREE
    pm = json.loads((PLAY / 'meta.json').read_text())
    assert pm['status'] == 'COMPLETE' and pm['engine_own_exit'] == 0
    assert pm['binary_sha256'] == BINARY_SHA and pm['source_tree'] == SOURCE_TREE
    old = pm['results'][f'old__AccomplishedAlchemist_{seed}_play']
    trial = pm['results'][f'trial__AccomplishedAlchemist_{seed}_play']
    assert 0 < old['wt'] < trial['wt']
    job = next(j for j in json.loads((PLAY / 'manifest.json').read_text())['jobs']
               if j['name'] == f'trial__AccomplishedAlchemist_{seed}_play')
    assert job['games'] == 1 and job['seed'] == job['game_index'] == seed
    job = copy.deepcopy(job)
    job.update(name=f'trial__AccomplishedAlchemist_{seed}_d8b0',
               depth=8, budget_ms=0, ignore_play_profile=True)
    suffix = f'-mem8-cap{cap_gb}' if mem_budget_mb else f'-cap{cap_gb}'
    dest = S8 / f'bpcomp1057dg-oldaa-d8-{seed}{suffix}'
    assert not dest.exists(), f'output exists: {dest}'
    if mem_budget_mb:
        controls = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/aa-cache8-controls-complete'
        control_meta = json.loads((controls / 'meta.json').read_text())
        assert control_meta['status'] == 'COMPLETE' and control_meta['engine_own_exit'] == 0
        assert control_meta['mem_budget_mb'] == 8192 and control_meta['rss_cap_gb'] == 8
        assert control_meta['binary_sha256'] == BINARY_SHA and control_meta['source_tree'] == SOURCE_TREE
        receipt = json.loads((controls / 'receipt.json').read_text())
        assert receipt and all(sha256(controls / name) == digest
                               for name, digest in receipt.items())
        results = json.loads((controls / 'results.json').read_text())
        assert len(results) == 5 and all(0 < row['wt'] <= 5 for row in results.values())
    meminfo = Path('/proc/meminfo').read_text()
    available_gb = int(next(line.split()[1] for line in meminfo.splitlines()
                            if line.startswith('MemAvailable:'))) / 1048576
    assert available_gb >= cap_gb + 4, f'insufficient memory headroom: {available_gb:.2f} GiB available'
    return old, trial, job, dest, available_gb


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--preflight', action='store_true')
    p.add_argument('--cap-gb', type=int, default=12)
    p.add_argument('--mem-budget-mb', type=int,
                   help='existing cache-memory budget; only the verified 8192 MiB control is accepted')
    p.add_argument('seed', type=int)
    a = p.parse_args()
    old, trial, job, dest, available_gb = preflight(a.seed, a.cap_gb, a.mem_budget_mb)
    print(json.dumps({'seed': a.seed, 'old_play_wt': old['wt'], 'A_play_wt': trial['wt'],
                      'output': str(dest), 'cap_gb': a.cap_gb,
                      'mem_available_gb': available_gb, 'mem_budget_mb': a.mem_budget_mb,
                      'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE}), flush=True)
    if a.preflight:
        return

    dest.mkdir(exist_ok=False)
    (dest / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'seed': a.seed,
            'binary': str(BINARY), 'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
            'play_manifest_sha256': PLAY_MANIFEST_SHA, 'play_old_wt': old['wt'],
            'play_A_wt': trial['wt'], 'rss_cap_gb': a.cap_gb,
            'mem_budget_mb': a.mem_budget_mb,
            'preflight_mem_available_gb': available_gb, 'workers': 1,
            'shared_engine_flags': {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'},
            'scope': 'candidate A-only d8/unlimited recovery of older fresh1059 AA later seed'}
    (dest / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = dict(os.environ)
    for key in list(env):
        if key.startswith('MTG_'):
            env.pop(key)
    env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1', MTG_FD_ORACLE='1',
               MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
    if a.mem_budget_mb:
        env['MTG_MEM_BUDGET_MB'] = str(a.mem_budget_mb)
    cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', str(a.cap_gb), '--',
           str(BINARY), '--batch', str(dest / 'manifest.json'), '--threads', '1',
           '--game-log-dir', str(dest / 'wins'), '--game-trace-dir', str(dest / 'traces')]
    with (dest / 'batch.out').open('w') as out, (dest / 'batch.err').open('w') as err:
        rc = subprocess.call(cmd, cwd=CANDIDATE, env=env, stdout=out, stderr=err)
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
                recovered=(0 < result['wt'] <= old['wt']) if result else None,
                cli_banners=len(re.findall(r'depth=8 budget=0ms source=cli', err)),
                fd_lines=[line for line in err.splitlines() if '[fd-diverge]' in line],
                completed_utc=utcnow())
    (dest / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'exit': rc, 'result': result, 'recovered': meta['recovered'],
                      'FD': len(meta['fd_lines'])}), flush=True)


if __name__ == '__main__':
    main()
