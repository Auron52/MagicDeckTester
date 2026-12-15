#!/usr/bin/env python3
"""Replay two fifth-population EDF later/lost seeds in one exact-candidate batch."""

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
FULL = S8 / 'bpcomp1057dg-full-shipped-1533000'
DEST = S8 / 'bpcomp1057dg-full-shipped-1533000-recover-EldraziDisplacerFlicker-pool2-cap8'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
MANIFEST_SHA = '65162ad4b234715505e707282b0de6a0f6de2d5e6f75afcc2c027e4a6ac58103'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
DECK = 'EldraziDisplacerFlicker'
SEEDS = (1533865, 1533883)
CAP_GB = 8


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def paired_chunk(seed):
    chunk = (seed - 1533000) // 10
    expected = set(range(1533000 + chunk * 10, 1533010 + chunk * 10))
    rows = {}
    for arm in ('old', 'trial'):
        stem = f'{arm}__{DECK}_fresh_c{chunk}'
        wins = (FULL / 'wins' / (stem + '.wins')).read_text().splitlines()
        units = (FULL / 'wins' / (stem + '.units')).read_text().splitlines()
        assert len(wins) == len(units) == 10, stem
        w = {}
        u = {}
        for line in wins:
            gi, wt, digest = line.split()
            gi = int(gi)
            assert gi not in w and re.fullmatch('[0-9a-f]{16}', digest)
            w[gi] = {'wt': int(wt), 'digest': digest}
        for line in units:
            gi, value = line.split()
            gi = int(gi)
            assert gi not in u
            u[gi] = int(value)
        assert set(w) == set(u) == expected
        rows[arm] = {**w[seed], 'units': u[seed]}
    score = lambda wt: wt if wt > 0 else 9
    assert score(rows['trial']['wt']) > score(rows['old']['wt'])
    return rows


def prepare():
    assert not DEST.exists(), DEST
    assert sha256(BINARY) == BINARY_SHA and sha256(FULL / 'manifest.json') == MANIFEST_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE,
                                   text=True).strip() == SOURCE_TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src', 'decks'],
                                       cwd=CANDIDATE).strip()
    meta = json.loads((FULL / 'meta.json').read_text())
    assert meta['status'] in ('RUNNING', 'ENGINE_COMPLETE', 'COMPLETE')
    assert meta['binary_sha256'] == BINARY_SHA and meta['source_tree'] == SOURCE_TREE
    assert meta['seed_base'] == 1533000 and meta['games_per_arm'] == 1000
    assert meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1',
                                           'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    play = {str(seed): paired_chunk(seed) for seed in SEEDS}
    manifest = json.loads((FULL / 'manifest.json').read_text())
    jobs = []
    for seed in SEEDS:
        chunk = (seed - 1533000) // 10
        template = next(j for j in manifest['jobs']
                        if j['name'] == f'trial__{DECK}_fresh_c{chunk}')
        job = copy.deepcopy(template)
        job.update(name=f'trial__{DECK}_{seed}_d8b0', games=1, seed=seed,
                   game_index=seed, depth=8, budget_ms=0, ignore_play_profile=True)
        jobs.append(job)
    available = int(next(line.split()[1] for line in Path('/proc/meminfo').read_text().splitlines()
                         if line.startswith('MemAvailable:'))) / 1048576
    assert available >= CAP_GB + 4, available
    return jobs, play, available


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--preflight', action='store_true')
    args = parser.parse_args()
    jobs, play, available = prepare()
    print(json.dumps({'jobs': len(jobs), 'seeds': list(SEEDS), 'cap_gb': CAP_GB,
                      'mem_available_gb': available, 'output': str(DEST)}), flush=True)
    if args.preflight:
        return
    DEST.mkdir(exist_ok=False)
    (DEST / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs},
                                                   indent=2) + '\n')
    run_meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'deck': DECK,
                'population': 'full-shipped-1533000', 'seeds': list(SEEDS),
                'play': play, 'binary_sha256': BINARY_SHA, 'source_tree': SOURCE_TREE,
                'runner_sha256': sha256(Path(__file__)),
                'full_manifest_sha256': MANIFEST_SHA, 'rss_cap_gb': CAP_GB,
                'workers': 1, 'preflight_mem_available_gb': available,
                'shared_engine_flags': {'MTG_BP_DEV_SEQ_ALL': '1',
                                        'MTG_DVS_DEFER_DEPTH_GUARD': '1'},
                'scope': 'comparison-only exact candidate depth-8/unlimited later-game recoveries'}
    (DEST / 'meta.json').write_text(json.dumps(run_meta, indent=2) + '\n')
    env = dict(os.environ)
    for key in list(env):
        if key.startswith('MTG_'):
            env.pop(key)
    env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
               MTG_FD_ORACLE='1', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
    cmd = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', str(CAP_GB), '--',
           str(BINARY), '--batch', str(DEST / 'manifest.json'), '--threads', '1',
           '--game-log-dir', str(DEST / 'wins'), '--game-trace-dir', str(DEST / 'traces')]
    with (DEST / 'batch.out').open('w') as out, (DEST / 'batch.err').open('w') as err:
        rc = subprocess.call(cmd, cwd=CANDIDATE, env=env, stdout=out, stderr=err)
    results = {}
    for job in jobs:
        seed = job['seed']
        win = DEST / 'wins' / (job['name'] + '.wins')
        units = DEST / 'wins' / (job['name'] + '.units')
        assert win.exists() == units.exists(), job['name']
        if not win.exists():
            results[str(seed)] = None
            continue
        w, u = win.read_text().split(), units.read_text().split()
        assert len(w) == 3 and len(u) == 2 and int(w[0]) == int(u[0]) == seed
        results[str(seed)] = {'wt': int(w[1]), 'digest': w[2], 'units': int(u[1])}
    score = lambda wt: wt if wt > 0 else 9
    run_meta.update(status='COMPLETE' if rc == 0 and all(results.values()) else 'FAILED',
                    engine_own_exit=rc, results=results,
                    recovered={seed: (0 < row['wt'] <= score(play[seed]['old']['wt']))
                               if row else None for seed, row in results.items()},
                    cli_banners=len(re.findall(r'depth=8 budget=0ms source=cli',
                                                (DEST / 'batch.err').read_text())),
                    completed_utc=utcnow())
    (DEST / 'meta.json').write_text(json.dumps(run_meta, indent=2) + '\n')
    print(json.dumps({'exit': rc, 'results': results, 'recovered': run_meta['recovered']}),
          flush=True)


if __name__ == '__main__':
    main()
