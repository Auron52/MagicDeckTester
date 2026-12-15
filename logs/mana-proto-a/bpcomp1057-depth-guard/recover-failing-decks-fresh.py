#!/usr/bin/env python3
"""Exact candidate d8/b0 replay of one fresh failing-deck A-later game."""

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
FULL = S8 / 'bpcomp1057dg-failing-decks-fresh-1527000'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
MANIFEST_SHA = '445e19e6232045a28cd2361bd482a28abac76aea53f73b5034b8ce3b11feeb5a'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def row(path, seed, fields):
    found = [parts for line in path.read_text().splitlines()
             if len(parts := line.split()) == fields and int(parts[0]) == seed]
    assert len(found) == 1, path
    return found[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--preflight', action='store_true')
    parser.add_argument('--cap-gb', type=int, default=4)
    parser.add_argument('target', help='Dragonstorm:SEED or Goblins:SEED')
    args = parser.parse_args()
    deck, seed_text = args.target.rsplit(':', 1)
    seed = int(seed_text)
    assert deck in ('Dragonstorm', 'Goblins') and 1527000 <= seed < 1532000
    assert 1 <= args.cap_gb <= 36
    assert sha256(FULL / 'manifest.json') == MANIFEST_SHA
    assert sha256(BINARY) == BINARY_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE,
                                   text=True).strip() == SOURCE_TREE
    full_meta = json.loads((FULL / 'meta.json').read_text())
    assert full_meta['status'] in ('RUNNING', 'COMPLETE')
    assert full_meta['binary_sha256'] == BINARY_SHA and full_meta['source_tree'] == SOURCE_TREE
    assert full_meta['seed_base'] == 1527000 and full_meta['games_per_arm_per_deck'] == 5000
    assert full_meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1',
                                                 'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    chunk = (seed - 1527000) // 10
    jobs = json.loads((FULL / 'manifest.json').read_text())['jobs']
    play = {}
    for arm in ('old', 'trial'):
        name = f'{arm}__{deck}_fresh_c{chunk}'
        matching = [job for job in jobs if job['name'] == name]
        assert len(matching) == 1
        template = matching[0]
        assert template['games'] == 10 and template['seed'] == template['game_index'] == 1527000 + chunk * 10
        win = row(FULL / 'wins' / (name + '.wins'), seed, 3)
        unit = row(FULL / 'wins' / (name + '.units'), seed, 2)
        assert int(unit[0]) == seed
        play[arm] = {'wt': int(win[1]), 'digest': win[2], 'units': int(unit[1])}
        if arm == 'trial':
            trial_job = copy.deepcopy(template)
    score = lambda turn: turn if turn > 0 else 9
    assert score(play['trial']['wt']) > score(play['old']['wt']), args.target
    trial_job.update(name=f'trial__{deck}_{seed}_d8b0', games=1,
                     seed=seed, game_index=seed, depth=8, budget_ms=0,
                     ignore_play_profile=True)
    dest = S8 / f'bpcomp1057dg-failing-decks-fresh-recover-{deck}-{seed}-cap{args.cap_gb}'
    assert not dest.exists(), dest
    available = int(next(line.split()[1] for line in Path('/proc/meminfo').read_text().splitlines()
                         if line.startswith('MemAvailable:'))) / 1048576
    assert available >= args.cap_gb + 4, f'insufficient memory headroom: {available:.2f} GiB'
    print(json.dumps({'target': args.target, 'play_original': play['old']['wt'],
                      'play_A': play['trial']['wt'], 'output': str(dest),
                      'cap_gb': args.cap_gb, 'available_gb': available}), flush=True)
    if args.preflight:
        return

    dest.mkdir()
    (dest / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0,
                                                   'jobs': [trial_job]}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'target': args.target,
            'play': play, 'full_manifest_sha256': MANIFEST_SHA,
            'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
            'workers': 1, 'rss_cap_gb': args.cap_gb,
            'available_gb_at_start': available,
            'shared_engine_flags': {'MTG_BP_DEV_SEQ_ALL': '1',
                                    'MTG_DVS_DEFER_DEPTH_GUARD': '1'}}
    (dest / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
               MTG_FD_ORACLE='1', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
    cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', str(args.cap_gb),
           '--', str(BINARY), '--batch', str(dest / 'manifest.json'), '--threads', '1',
           '--game-log-dir', str(dest / 'wins'), '--game-trace-dir', str(dest / 'traces')]
    with (dest / 'batch.out').open('w') as stdout, (dest / 'batch.err').open('w') as stderr:
        rc = subprocess.call(cmd, cwd=CANDIDATE, env=env, stdout=stdout, stderr=stderr)
    win_path = dest / 'wins' / (trial_job['name'] + '.wins')
    unit_path = dest / 'wins' / (trial_job['name'] + '.units')
    assert win_path.exists() == unit_path.exists()
    result = None
    if win_path.exists():
        win = row(win_path, seed, 3)
        unit = row(unit_path, seed, 2)
        assert int(unit[0]) == seed
        result = {'wt': int(win[1]), 'digest': win[2], 'units': int(unit[1])}
    err = (dest / 'batch.err').read_text()
    meta.update(status='COMPLETE' if rc == 0 and result is not None else 'FAILED',
                engine_own_exit=rc, result=result,
                recovered=(0 < result['wt'] <= play['old']['wt']) if result else None,
                cli_banners=len(re.findall(r'depth=8 budget=0ms source=cli', err)),
                fd_lines=[line for line in err.splitlines() if '[fd-diverge]' in line],
                completed_utc=utcnow())
    (dest / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'engine_own_exit': rc, 'result': result,
                      'recovered': meta['recovered']}), flush=True)


if __name__ == '__main__':
    main()
