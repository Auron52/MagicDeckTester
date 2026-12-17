#!/usr/bin/env python3
"""Same-Release-binary focused test of sidecar compound allowance."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-compound-sidecar-20261217')
ROOT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
FIRST = ROOT / 'narrow-slotbound-depth1-focused/depth1slots4/manifest.json'
PUBLISHED = ROOT / 'narrow-slotbound-depth1-published/manifest.json'
FRESH = ROOT / 'narrow-slotbound-depth1-heldout/manifest.json'
FLAGS = ROOT / 'narrow-slotbound-depth1-published/meta.json'
OUT = ROOT / 'narrow-compound-isolated-walker-focused'
BINARY = SOURCE / 'build/Release/mtg'
BASE_TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', '17ad75418:src'], cwd=SOURCE, text=True).strip() == BASE_TREE
    assert BINARY.exists()
    base_meta = json.loads(FLAGS.read_text())
    assert base_meta['status'] == 'ENGINE_COMPLETE' and base_meta['source_tree'] == BASE_TREE
    jobs = [dict(job) for job in json.loads(FIRST.read_text())['jobs']]
    published = json.loads(PUBLISHED.read_text())['jobs']
    treefolk = next(job for job in published if job['name'] == 'trial__Treefolk_alpha_bloom_c79')
    jobs.append(dict(treefolk, name='compound__Treefolk_1541796', games=1,
                     seed=1541796, game_index=1541796))
    fresh = json.loads(FRESH.read_text())['jobs']
    cyclone = next(job for job in fresh if job['name'] == 'trial__UnpredictableCyclone_alpha_bloom_c74')
    jobs.append(dict(cyclone, name='compound__UnpredictableCyclone_1542744', games=1,
                     seed=1542744, game_index=1542744))
    maze = next(job for job in published if job['name'] == 'trial__MazesEnd_alpha_bloom_c42')
    jobs.append(dict(maze, name='compound__MazesEnd_1541424', games=1,
                     seed=1541424, game_index=1541424))
    assert len(jobs) == 10 and all(job['games'] == 1 for job in jobs)
    OUT.mkdir(parents=True)
    manifest = OUT / 'manifest.json'
    manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': jobs}, indent=2) + '\n')
    source_diff = subprocess.check_output(['git', 'diff', '17ad75418', '--', 'src/ai/TurnSolver.cpp'], cwd=SOURCE)
    assert source_diff
    (OUT / 'source.diff').write_bytes(source_diff)
    meta = {'status': 'RUNNING', 'started_utc': now(), 'base_tree': BASE_TREE,
            'source_file_sha256': sha(SOURCE / 'src/ai/TurnSolver.cpp'),
            'source_diff_sha256': sha(OUT / 'source.diff'),
            'binary_sha256': sha(BINARY), 'manifest_sha256': sha(manifest),
            'runner_sha256': sha(Path(__file__)), 'jobs': len(jobs), 'arms': []}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    variants = {
        'off': {'MTG_MANA_WAVE_CADENCE': '0', 'MTG_MANA_COMPOUND_EARLY': '0',
                'MTG_MANA_COMPOUND_SIDECAR': '0', 'MTG_MANA_COMPOUND_NOW_ONLY': '0'},
        'sidecar': {'MTG_MANA_WAVE_CADENCE': '0', 'MTG_MANA_COMPOUND_EARLY': '1',
                    'MTG_MANA_COMPOUND_SIDECAR': '1', 'MTG_MANA_COMPOUND_NOW_ONLY': '1'},
    }
    results = {}
    for label, overrides in variants.items():
        arm = OUT / label
        arm.mkdir()
        flags = dict(base_meta['flags'], MTG_RSS_CAP_GB='6')
        flags.update(overrides)
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(flags)
        with (arm / 'batch.out').open('w') as stdout, (arm / 'batch.err').open('w') as stderr:
            proc = subprocess.run([str(BINARY), '--batch', str(manifest), '--threads', '1',
                                   '--game-log-dir', str(arm / 'wins')],
                                  cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
        assert proc.returncode == 0, label
        rows = []
        for job in jobs:
            name = job['name']
            seed, wt, digest = (arm / 'wins' / (name + '.wins')).read_text().split()
            unit_seed, units = (arm / 'wins' / (name + '.units')).read_text().split()
            assert int(seed) == int(unit_seed) == job['seed']
            rows.append({'name': name, 'seed': job['seed'], 'wt': int(wt),
                         'digest': digest, 'units': int(units)})
        results[label] = {'flags': flags, 'rows': rows,
                          'batch_out_sha256': sha(arm / 'batch.out'),
                          'batch_err_sha256': sha(arm / 'batch.err')}
        meta['arms'].append(label)
        (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
        print(label, [(row['name'].split('__', 1)[-1], row['wt']) for row in rows], flush=True)
    result = {'status': 'COMPLETE', 'base_tree': BASE_TREE,
              'source_file_sha256': meta['source_file_sha256'],
              'binary_sha256': meta['binary_sha256'], 'manifest_sha256': meta['manifest_sha256'],
              'runner_sha256': meta['runner_sha256'], 'arms': results}
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    meta['status'] = 'COMPLETE'
    meta['finished_utc'] = now()
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')


if __name__ == '__main__':
    main()
