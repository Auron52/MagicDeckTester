#!/usr/bin/env python3
"""Replay one full-population candidate A later/lost seed at depth 8, budget 0.

Usage: recover-full-later.py [--preflight] [--cap-gb N] DECK:SEED
The completed full population supplies the exact arm template and original
play-turn threshold. Each invocation writes one independent A-only job.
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
FULL = S8 / 'bpcomp1057dgfull1069'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
MANIFEST_SHA = '8807dee4a735f652f01b95fb45bf89a9bcc412b407b018309fbaba4ae21fafc7'


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def preflight(deck, seed, cap_gb):
    assert 1 <= cap_gb <= 36
    assert sha256(BINARY) == BINARY_SHA
    source = subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE, text=True).strip()
    assert source == SOURCE_TREE
    assert sha256(FULL / 'manifest.json') == MANIFEST_SHA
    full_meta = json.loads((FULL / 'meta.json').read_text())
    assert full_meta['status'] == 'COMPLETE' and full_meta['engine_own_exit'] == 0
    assert full_meta['binary_sha256'] == BINARY_SHA and full_meta['source_tree'] == SOURCE_TREE
    result = json.loads((FULL / 'result.json').read_text())
    assert result['status'] == 'COMPLETE' and result['binary_sha256'] == BINARY_SHA
    assert deck in result['decks']
    changes = [c for c in result['decks'][deck]['changes'] if c['gi'] == seed and c['kind'] in ('later', 'lost')]
    assert len(changes) == 1, f'{deck}:{seed} is not a later/lost A game'
    change = changes[0]
    assert 1524000 <= seed < 1525000
    job = next(j for j in json.loads((FULL / 'manifest.json').read_text())['jobs']
               if j['name'] == f'trial__{deck}_fresh_c{(seed - 1524000) // 10}')
    assert job['seed'] <= seed < job['seed'] + job['games']
    job = copy.deepcopy(job)
    job.update(name=f'trial__{deck}_{seed}_d8b0', games=1, seed=seed,
               game_index=seed, depth=8, budget_ms=0, ignore_play_profile=True)
    dest = S8 / f'bpcomp1057dgfull1069-recover-{deck}-{seed}-cap{cap_gb}'
    assert not dest.exists(), f'output exists: {dest}'
    meminfo = Path('/proc/meminfo').read_text()
    available_gb = int(next(line.split()[1] for line in meminfo.splitlines()
                            if line.startswith('MemAvailable:'))) / 1048576
    assert available_gb >= cap_gb + 4, f'insufficient memory headroom: {available_gb:.2f} GiB available'
    return change, job, dest, available_gb


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--preflight', action='store_true')
    p.add_argument('--cap-gb', type=int, default=36,
                   help='one-worker RSS cap in GiB (default 36; smaller retries use a distinct output path)')
    p.add_argument('target', help='deck:seed, using the deck key in result.json')
    a = p.parse_args()
    deck, seed_text = a.target.rsplit(':', 1)
    seed = int(seed_text)
    change, job, dest, available_gb = preflight(deck, seed, a.cap_gb)
    print(json.dumps({'target': a.target, 'play_old_wt': change['old_wt'],
                      'play_A_wt': change['new_wt'], 'output': str(dest),
                      'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
                      'cap_gb': a.cap_gb, 'mem_available_gb': available_gb}), flush=True)
    if a.preflight:
        return

    dest.mkdir(exist_ok=False)
    (dest / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'target': a.target,
            'binary': str(BINARY), 'binary_sha256': BINARY_SHA,
            'source_tree': SOURCE_TREE, 'full_manifest_sha256': MANIFEST_SHA,
            'play_old_wt': change['old_wt'], 'play_A_wt': change['new_wt'],
            'workers': 1, 'rss_cap_gb': a.cap_gb,
            'preflight_mem_available_gb': available_gb,
            'shared_engine_flags': {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1'},
            'scope': 'comparison-only candidate A depth-8/unlimited later-game recovery'}
    (dest / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = dict(os.environ)
    for key in list(env):
        if key.startswith('MTG_'):
            env.pop(key)
    env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
               MTG_FD_ORACLE='1', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
    cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', str(a.cap_gb), '--',
           str(BINARY), '--batch', str(dest / 'manifest.json'), '--threads', '1',
           '--game-log-dir', str(dest / 'wins'), '--game-trace-dir', str(dest / 'traces')]
    with (dest / 'batch.out').open('w') as out, (dest / 'batch.err').open('w') as err:
        rc = subprocess.call(cmd, cwd=CANDIDATE, env=env, stdout=out, stderr=err)
    win = dest / 'wins' / (job['name'] + '.wins')
    units = dest / 'wins' / (job['name'] + '.units')
    assert win.exists() == units.exists(), 'partial win/unit pair'
    replay = None
    if win.exists():
        w, u = win.read_text().split(), units.read_text().split()
        assert int(w[0]) == int(u[0]) == seed
        replay = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
    meta.update(status='COMPLETE' if rc == 0 and replay is not None else 'FAILED',
                engine_own_exit=rc, result=replay,
                recovered=(replay['wt'] > 0 and replay['wt'] <= change['old_wt']) if replay else None,
                cli_banners=len(re.findall(r'depth=8 budget=0ms source=cli', (dest / 'batch.err').read_text())),
                completed_utc=utcnow())
    (dest / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'exit': rc, 'result': replay, 'recovered': meta['recovered']}), flush=True)


if __name__ == '__main__':
    main()
