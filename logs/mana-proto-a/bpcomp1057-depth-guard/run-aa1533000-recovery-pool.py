#!/usr/bin/env python3
"""Replay the six remaining fifth-population Alchemist later games in one lane batch."""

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
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
FULL = S8 / 'bpcomp1057dg-full-shipped-1533000'
DEST = S8 / 'bpcomp1057dg-full-shipped-1533000-recover-AccomplishedAlchemist-pool6-cap8'
BINARY = S8 / 'bpcomp1057/mtg-bpc1-dg'
MANIFEST_SHA = '65162ad4b234715505e707282b0de6a0f6de2d5e6f75afcc2c027e4a6ac58103'
BINARY_SHA = 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
SOURCE_TREE = '949c0e3d77b59231a04f6c6305b34a6a76b31b12'
ALL_LATER = (1533153, 1533165, 1533463, 1533526, 1533538, 1533689, 1533838)
EXCLUDED = 1533165  # Its separately preflighted one-game replay is already queued.
CAP_GB = 8


def utcnow():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def deck_rows():
    rows = {}
    for arm in ('old', 'trial'):
        arm_rows = {}
        for chunk in range(100):
            stem = f'{arm}__AccomplishedAlchemist_fresh_c{chunk}'
            win_lines = (FULL / 'wins' / (stem + '.wins')).read_text().splitlines()
            unit_lines = (FULL / 'wins' / (stem + '.units')).read_text().splitlines()
            assert len(win_lines) == len(unit_lines) == 10, stem
            wins = {}
            units = {}
            for line in win_lines:
                seed, wt, digest = line.split()
                assert re.fullmatch('[0-9a-f]{16}', digest)
                assert int(seed) not in wins
                wins[int(seed)] = {'wt': int(wt), 'digest': digest}
            for line in unit_lines:
                seed, value = line.split()
                assert int(seed) not in units
                units[int(seed)] = int(value)
            expected = set(range(1533000 + 10 * chunk, 1533010 + 10 * chunk))
            assert set(wins) == set(units) == expected, stem
            for seed in expected:
                assert seed not in arm_rows
                arm_rows[seed] = {**wins[seed], 'units': units[seed]}
        assert set(arm_rows) == set(range(1533000, 1534000))
        rows[arm] = arm_rows
    return rows


def prepare():
    assert not DEST.exists(), DEST
    assert sha256(BINARY) == BINARY_SHA and sha256(FULL / 'manifest.json') == MANIFEST_SHA
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=CANDIDATE,
                                   text=True).strip() == SOURCE_TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src', 'decks'],
                                       cwd=CANDIDATE).strip()
    full_meta = json.loads((FULL / 'meta.json').read_text())
    assert full_meta['status'] in ('RUNNING', 'ENGINE_COMPLETE', 'COMPLETE')
    assert full_meta['binary_sha256'] == BINARY_SHA and full_meta['source_tree'] == SOURCE_TREE
    assert full_meta['shared_engine_flags'] == {'MTG_BP_DEV_SEQ_ALL': '1',
                                                'MTG_DVS_DEFER_DEPTH_GUARD': '1'}
    assert full_meta['seed_base'] == 1533000 and full_meta['games_per_arm'] == 1000
    rows = deck_rows()
    score = lambda wt: wt if wt > 0 else 9
    later = tuple(seed for seed in sorted(rows['old'])
                  if score(rows['trial'][seed]['wt']) > score(rows['old'][seed]['wt']))
    assert later == ALL_LATER, later
    assert sum(score(rows['trial'][seed]['wt']) - score(rows['old'][seed]['wt'])
               for seed in rows['old']) == 1
    separate = S8 / 'bpcomp1057dg-full-shipped-1533000-recover-AccomplishedAlchemist-1533165-cap6'
    separate_meta = json.loads((separate / 'meta.json').read_text())
    assert separate_meta['target'] == f'AccomplishedAlchemist:{EXCLUDED}'
    assert separate_meta['binary_sha256'] == BINARY_SHA
    assert separate_meta['status'] in ('RUNNING', 'COMPLETE')
    source_jobs = json.loads((FULL / 'manifest.json').read_text())['jobs']
    jobs = []
    for seed in ALL_LATER:
        if seed == EXCLUDED:
            continue
        chunk = (seed - 1533000) // 10
        template = next(j for j in source_jobs
                        if j['name'] == f'trial__AccomplishedAlchemist_fresh_c{chunk}')
        job = copy.deepcopy(template)
        job.update(name=f'trial__AccomplishedAlchemist_{seed}_d8b0', games=1,
                   seed=seed, game_index=seed, depth=8, budget_ms=0,
                   ignore_play_profile=True)
        jobs.append(job)
    assert len(jobs) == 6
    available = int(next(line.split()[1] for line in Path('/proc/meminfo').read_text().splitlines()
                         if line.startswith('MemAvailable:'))) / 1048576
    assert available >= CAP_GB + 4, available
    return jobs, {str(seed): {arm: rows[arm][seed] for arm in ('old', 'trial')}
                  for seed in ALL_LATER if seed != EXCLUDED}, available


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--preflight', action='store_true')
    args = parser.parse_args()
    jobs, play, available = prepare()
    print(json.dumps({'jobs': len(jobs), 'seeds': [j['seed'] for j in jobs],
                      'excluded': EXCLUDED, 'cap_gb': CAP_GB,
                      'mem_available_gb': available, 'output': str(DEST)}), flush=True)
    if args.preflight:
        return
    DEST.mkdir(exist_ok=False)
    (DEST / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs},
                                                   indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': utcnow(), 'deck': 'AccomplishedAlchemist',
            'population': 'full-shipped-1533000', 'seeds': [j['seed'] for j in jobs],
            'excluded_seed': EXCLUDED, 'play': play, 'binary_sha256': BINARY_SHA,
            'runner_sha256': sha256(Path(__file__)),
            'source_tree': SOURCE_TREE, 'full_manifest_sha256': MANIFEST_SHA,
            'rss_cap_gb': CAP_GB, 'workers': 1, 'preflight_mem_available_gb': available,
            'shared_engine_flags': {'MTG_BP_DEV_SEQ_ALL': '1',
                                    'MTG_DVS_DEFER_DEPTH_GUARD': '1'},
            'scope': 'comparison-only exact candidate depth-8/unlimited later-game recoveries'}
    (DEST / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = dict(os.environ)
    for key in list(env):
        if key.startswith('MTG_'):
            env.pop(key)
    env.update(MTG_BP_DEV_SEQ_ALL='1', MTG_DVS_DEFER_DEPTH_GUARD='1',
               MTG_FD_ORACLE='1', MTG_MANA_SOLVER_PLAY_STATS='1', MTG_DUMP_UNITS='1')
    command = ['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', str(CAP_GB), '--',
               str(BINARY), '--batch', str(DEST / 'manifest.json'), '--threads', '1',
               '--game-log-dir', str(DEST / 'wins'), '--game-trace-dir', str(DEST / 'traces')]
    with (DEST / 'batch.out').open('w') as out, (DEST / 'batch.err').open('w') as err:
        rc = subprocess.call(command, cwd=CANDIDATE, env=env, stdout=out, stderr=err)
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
    meta.update(status='COMPLETE' if rc == 0 and all(results.values()) else 'FAILED',
                engine_own_exit=rc, results=results,
                recovered={seed: (0 < row['wt'] <= play[seed]['old']['wt']) if row else None
                           for seed, row in results.items()},
                cli_banners=len(re.findall(r'depth=8 budget=0ms source=cli',
                                            (DEST / 'batch.err').read_text())),
                completed_utc=utcnow())
    (DEST / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'exit': rc, 'results': results, 'recovered': meta['recovered']}), flush=True)


if __name__ == '__main__':
    main()
