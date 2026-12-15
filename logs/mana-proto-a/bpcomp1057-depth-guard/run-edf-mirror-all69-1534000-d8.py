#!/usr/bin/env python3
"""Exact PGO depth-8/unlimited replay of sixth-block later games under the EDF mirror."""

import datetime
import gzip
import hashlib
import json
import os
import subprocess
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
PROBE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-edf-m2-mirror')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
PUBLISHED = BASE / 'full-shipped-1534000-complete'
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
OUT = S8 / 'edf-mirror-all69-1534000-d8'
BINARY = PROBE / 'build/PGO/mtg'
TREE = '11553d2f4f1c09c445d5637aed82efc909ada9bf'
COMMIT = '0b8259f810d651790dadc1ec8c05a5baab4839bc'
TARGETS = (('AccomplishedAlchemist', 1534061),
           ('AccomplishedAlchemist', 1534487),
           ('Dragonstorm', 1534904),
           ('EldraziDisplacerFlicker', 1534798),
           ('EldraziDisplacerFlicker', 1534977))
SHARED = {'MTG_BP_DEV_SEQ_ALL': '1', 'MTG_DVS_DEFER_DEPTH_GUARD': '1',
          'MTG_FD_ORACLE': '1', 'MTG_DUMP_UNITS': '1'}


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=PROBE, text=True).strip() == COMMIT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=PROBE, text=True).strip() == TREE
    assert not subprocess.check_output(['git', 'status', '--porcelain', '--', 'src'], cwd=PROBE).strip()
    assert (PROBE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    assert BINARY.is_file()
    binary_sha = sha256(BINARY)
    with gzip.open(PUBLISHED / 'all-games.json.gz', 'rt') as stream:
        published = json.load(stream)
    jobs = []
    source_hashes = {}
    for deck, seed in TARGETS:
        path = BASE / f'full-shipped-1534000-recover/{deck}-{seed}/manifest.json'
        source_hashes[f'{deck}:{seed}'] = sha256(path)
        source = json.loads(path.read_text())['jobs']
        assert len(source) == 1
        job = dict(source[0])
        assert job['seed'] == job['game_index'] == seed and job['games'] == 1
        assert job['depth'] == 8 and job['budget_ms'] == 0 and job['ignore_play_profile'] is True
        assert job['name'] == f'trial__{deck}_{seed}_d8b0'
        job['flags'] = dict(job['flags'])
        assert 'MTG_EDF_EMPTY_M2_MIRROR' not in job['flags']
        job['flags']['MTG_EDF_EMPTY_M2_MIRROR'] = True
        jobs.append(job)
    OUT.mkdir()
    (OUT / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_commit': COMMIT,
            'source_tree': TREE, 'binary_sha256': binary_sha,
            'pgo_src_tree': (PROBE / 'build/PGO/SRC_TREE').read_text().strip(),
            'published_all_games_sha256': sha256(PUBLISHED / 'all-games.json.gz'),
            'source_recovery_manifest_sha256': source_hashes,
            'runner_sha256': sha256(Path(__file__)), 'jobs': len(jobs),
            'flags': SHARED, 'slots': 2, 'rss_cap_gb_per_slot': 4}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    env = {key: value for key, value in os.environ.items() if not key.startswith('MTG_')}
    env.update(SHARED)
    command = ['bash', 'scripts/box_lane.sh', '--slots', '2', '--cap-gb', '4', '--',
               str(BINARY), '--batch', str(OUT / 'manifest.json'), '--threads', '2',
               '--game-log-dir', str(OUT / 'wins')]
    with (OUT / 'batch.out').open('w') as stdout, (OUT / 'batch.err').open('w') as stderr:
        rc = subprocess.call(command, cwd=PROBE, env=env, stdout=stdout, stderr=stderr)
    rows = {}
    for job in jobs:
        name, seed = job['name'], job['seed']
        win = (OUT / 'wins' / (name + '.wins')).read_text().split()
        units = (OUT / 'wins' / (name + '.units')).read_text().split()
        assert len(win) == 3 and len(units) == 2
        assert int(win[0]) == int(units[0]) == seed
        deck = name.split('__', 1)[1].rsplit('_', 2)[0]
        original = published[deck]['old'][str(seed)]['wt']
        rows[f'{deck}:{seed}'] = {'original_play_turn': original,
                                 'd8_turn': int(win[1]), 'digest': win[2],
                                 'units': int(units[1]),
                                 'recovered': int(win[1]) > 0 and int(win[1]) <= original}
    stderr = (OUT / 'batch.err').read_text()
    meta.update(status='COMPLETE' if rc == 0 else 'ENGINE_FAILED',
                finished_utc=now(), engine_exit=rc, fd_lines=[line for line in stderr.splitlines()
                                                        if '[fd-diverge]' in line], rows=rows)
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    print(json.dumps({'engine_exit': rc, 'rows': rows, 'fd_count': len(meta['fd_lines'])}, indent=2), flush=True)
    assert rc == 0 and all(row['recovered'] for row in rows.values()) and not meta['fd_lines']


if __name__ == '__main__':
    main()
