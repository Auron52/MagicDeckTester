#!/usr/bin/env python3
"""Verify reserve-off restores both fresh Storage Lands wins exactly."""

import gzip
import hashlib
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
FRESH = HERE.parent / 'bp-wave-balanced-positive-fresh1542000-complete'
meta = json.loads((HERE / 'meta.json').read_text())
receipt = json.loads((HERE / 'control-flags.json').read_text())
fresh_meta = json.loads((FRESH / 'meta.json').read_text())
population = json.load(gzip.open(FRESH / 'all-games.json.gz', 'rt'))
source_jobs = json.loads((FRESH / 'manifest.json').read_text())['jobs']
assert meta['source_tree'] == fresh_meta['source_tree']
assert meta['binary_sha256'] == fresh_meta['binary_sha256']
assert meta['flags'] == fresh_meta['flags']
assert meta['seeds'] == [1542271, 1542473]
assert receipt['source_commit'] == fresh_meta['source_commit']
assert receipt['source_tree'] == meta['source_tree']
assert receipt['binary_sha256'] == meta['binary_sha256']
assert receipt['fresh_manifest_sha256'] == fresh_meta['manifest_sha256']
assert receipt['small_job_lane_slots'] == 1
for pct in (0, 10):
    folder = HERE / f'reserve{pct}'
    manifest_bytes = (folder / 'manifest.json').read_bytes()
    jobs = json.loads(manifest_bytes)['jobs']
    control = receipt['runs'][f'reserve{pct}']
    assert control['manifest_sha256'] == hashlib.sha256(manifest_bytes).hexdigest()
    assert control['engine_threads'] == 1
    expected_flags = dict(fresh_meta['flags'])
    expected_flags['MTG_BP_WAVE_RESERVE_PCT'] = str(pct)
    assert control['flags'] == expected_flags
    assert len(jobs) == 2
    assert '=== BATCH done (2 jobs, 2 games) ===' in (folder / 'batch.out').read_text()
    assert '[fd-diverge]' not in (folder / 'batch.err').read_text()
    for job in jobs:
        seed = job['seed']
        assert seed in meta['seeds']
        assert job['game_index'] == seed and job['games'] == 1
        assert job['name'].startswith('trial__StorageLands_alpha_bloom_c')
        assert job['name'].endswith(f'_seed{seed}_reserve{pct}')
        source = [item for item in source_jobs
                  if item['name'].startswith('trial__StorageLands_alpha_bloom_c')
                  and item['seed'] <= seed < item['seed'] + item['games']]
        assert len(source) == 1
        assert all(job[key] == source[0][key]
                   for key in ('deck', 'profile', 'flags', 'starting_life', 'opponent_heads'))
        win = (folder / 'wins' / (job['name'] + '.wins')).read_text().split()
        units = (folder / 'wins' / (job['name'] + '.units')).read_text().split()
        assert win[0] == units[0] == str(seed)
        expected = population['StorageLands']['old' if pct == 0 else 'trial'][str(seed)]
        assert (int(win[1]), win[2], int(units[1])) == \
               tuple(expected[key] for key in ('wt', 'digest', 'units'))
print('verified: reserve off restores both Storage Lands T6 rows exactly; on reproduces T7')
