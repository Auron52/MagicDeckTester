#!/usr/bin/env python3
"""Replay the fresh Cyclone loss under same-binary scheduling controls."""

import datetime
import hashlib
import json
import os
import subprocess
from pathlib import Path

SOURCE = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-wave-stream-20261217')
ROOT = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
BASE = ROOT / 'narrow-slotbound-depth1-heldout'
OUT = ROOT / 'narrow-depth1-cyclone1542744'
BINARY = SOURCE / 'build/PGO/mtg'
TREE = '649ea39a2f463d8833a38f248a164fee7be05c55'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def main():
    assert not OUT.exists(), OUT
    assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=SOURCE, text=True).strip() == TREE
    assert (SOURCE / 'build/PGO/SRC_TREE').read_text().strip() == TREE
    base_meta = json.loads((BASE / 'meta.json').read_text())
    assert base_meta['status'] in ('RUNNING', 'ENGINE_COMPLETE')
    assert base_meta['binary_sha256'] == sha(BINARY)
    jobs = json.loads((BASE / 'manifest.json').read_text())['jobs']
    template = next(job for job in jobs if job['name'] == 'trial__UnpredictableCyclone_alpha_bloom_c74')
    assert template['seed'] == 1542740 and template['games'] == 10
    job = dict(template, name='trial__UnpredictableCyclone_1542744',
               seed=1542744, game_index=1542744, games=1)
    expected = {'wt': 4, 'digest': '6ba72dd324d98d39'}
    variants = {
        'depth1': ({}, {}),
        'no_stream': ({'MTG_MANA_WAVE_CADENCE': '0'}, {}),
        'a_schedule': ({'MTG_MANA_WAVE_CADENCE': '0', 'MTG_MANA_WAVE_BURST': '1',
                        'MTG_MANA_WAVE_EARLY_PCT': '0',
                        'MTG_BP_WAVE_RESERVE_MAX_UNSCANNED': '0',
                        'MTG_BP_WAVE_RESERVE_MAX_SLOTS': '0'}, {}),
        'tail3': ({'MTG_MANA_WAVE_CADENCE': '0', 'MTG_MANA_WAVE_TAIL': '3'}, {}),
        'exact': ({}, {'depth': 8, 'budget_ms': 0, 'ignore_play_profile': True}),
    }
    OUT.mkdir(parents=True)
    meta = {'status': 'RUNNING', 'started_utc': now(), 'source_tree': TREE,
            'binary_sha256': sha(BINARY), 'source_manifest_sha256': sha(BASE / 'manifest.json'),
            'runner_sha256': sha(Path(__file__)), 'expected_a': expected,
            'variants': list(variants)}
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    rows = []
    for label, (overrides, job_overrides) in variants.items():
        arm = OUT / label
        arm.mkdir()
        manifest = arm / 'manifest.json'
        this_job = dict(job, **job_overrides)
        manifest.write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [this_job]}, indent=2) + '\n')
        flags = dict(base_meta['flags'], MTG_RSS_CAP_GB='6')
        flags.update(overrides)
        env = {k: v for k, v in os.environ.items() if not k.startswith('MTG_')}
        env.update(flags)
        with (arm / 'batch.out').open('w') as stdout, (arm / 'batch.err').open('w') as stderr:
            proc = subprocess.run([str(BINARY), '--batch', str(manifest), '--threads', '1',
                                   '--game-log-dir', str(arm / 'wins')],
                                  cwd=SOURCE, env=env, stdout=stdout, stderr=stderr)
        assert proc.returncode == 0, label
        win = (arm / 'wins' / (job['name'] + '.wins')).read_text().split()
        unit = (arm / 'wins' / (job['name'] + '.units')).read_text().split()
        assert int(win[0]) == int(unit[0]) == 1542744
        row = {'arm': label, 'flags': flags, 'manifest_sha256': sha(manifest),
               'wt': int(win[1]), 'digest': win[2], 'units': int(unit[1])}
        rows.append(row)
        print(label, row['wt'], row['digest'], row['units'], flush=True)
    result = {'status': 'COMPLETE', 'finished_utc': now(), 'source_tree': TREE,
              'binary_sha256': sha(BINARY), 'source_manifest_sha256': sha(BASE / 'manifest.json'),
              'runner_sha256': sha(Path(__file__)), 'expected_a': expected, 'rows': rows}
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    meta['status'] = 'COMPLETE'
    meta['finished_utc'] = now()
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')


if __name__ == '__main__':
    main()
