#!/usr/bin/env python3
"""Verify all five fresh later-game exact recoveries and Hydras ablation."""

import gzip
import hashlib
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
FULL = HERE.parent / 'full-alpha-bloom-1541000-complete'
meta = json.loads((HERE / 'meta.json').read_text())
fresh_meta = json.loads((FULL / 'meta.json').read_text())
result = json.loads((FULL / 'result.json').read_text())
population = json.load(gzip.open(FULL / 'all-games.json.gz', 'rt'))
fresh_manifest_bytes = (FULL / 'manifest.json').read_bytes()
source_jobs = json.loads(fresh_manifest_bytes)['jobs']
assert hashlib.sha256(fresh_manifest_bytes).hexdigest() == meta['fresh_manifest_sha256']
assert meta['source_tree'] == fresh_meta['source_tree'] == result['source_tree']
assert meta['binary_sha256'] == fresh_meta['binary_sha256'] == result['binary_sha256']
assert meta['replay_flags']['MTG_LA_START_ALPHA_PCT'] == '126'
assert meta['hydras_control_flags']['MTG_LA_START_ALPHA_PCT'] == '110'

later = {(row['deck'], row['seed']): row for row in result['changes'] if row['delta'] > 0}
assert len(later) == result['later_or_lost'] == 5
found = set()
for folder in meta['replays']:
    d = HERE / 'replays' / folder
    deck, seed_text = folder.rsplit('-', 1)
    seed = int(seed_text)
    assert (deck, seed) in later
    job = json.loads((d / 'manifest.json').read_text())['jobs'][0]
    assert job['name'].startswith(f'trial__{deck}_alpha_bloom_c')
    assert job['seed'] == job['game_index'] == seed and job['games'] == 1
    assert job['depth'] == 8 and job['budget_ms'] == 0
    assert job['ignore_play_profile'] is True and job['max_turns'] == 8
    source = [x for x in source_jobs if x['name'].startswith(f'trial__{deck}_alpha_bloom_c')
              and x['seed'] <= seed < x['seed'] + x['games']]
    assert len(source) == 1
    assert all(job[key] == source[0][key]
               for key in ('deck', 'profile', 'flags', 'starting_life', 'opponent_heads'))
    assert '=== BATCH done (1 jobs, 1 games) ===' in (d / 'batch.out').read_text()
    assert '[fd-diverge]' not in gzip.open(d / 'batch.err.gz', 'rt').read()
    win = (d / 'wins' / f"{job['name']}.wins").read_text().split()
    units = (d / 'wins' / f"{job['name']}.units").read_text().split()
    assert int(win[0]) == int(units[0]) == seed
    assert int(units[1]) > 0 and len(win[2]) == 16
    old = population[deck]['old'][seed_text]
    trial = population[deck]['trial'][seed_text]
    assert (old['wt'], trial['wt']) == (later[deck, seed]['old_wt'],
                                      later[deck, seed]['trial_wt'])
    assert int(win[1]) == old['wt'] < trial['wt']
    found.add((deck, seed))
assert found == set(later)

control = HERE / 'alpha110-hydras'
jobs = json.loads((control / 'manifest.json').read_text())['jobs']
assert len(jobs) == 2 and {job['name'].split('__', 1)[0] for job in jobs} == {'old', 'trial'}
assert '=== BATCH done (2 jobs, 2 games) ===' in (control / 'batch.out').read_text()
assert '[fd-diverge]' not in gzip.open(control / 'batch.err.gz', 'rt').read()
for job in jobs:
    arm = job['name'].split('__', 1)[0]
    assert job['seed'] == job['game_index'] == 1541284 and job['games'] == 1
    source = [x for x in source_jobs if x['name'].startswith(f'{arm}__Hydras_alpha_bloom_c')
              and x['seed'] <= 1541284 < x['seed'] + x['games']]
    assert len(source) == 1
    assert all(job[key] == source[0][key]
               for key in ('deck', 'profile', 'flags', 'starting_life', 'opponent_heads'))
    win = (control / 'wins' / f"{job['name']}.wins").read_text().split()
    units = (control / 'wins' / f"{job['name']}.units").read_text().split()
    assert win[0] == units[0] == '1541284'
    assert {'wt': int(win[1]), 'digest': win[2], 'units': int(units[1])} == \
           population['Hydras'][arm]['1541284']

print('verified: five current-source exact recoveries and Hydras alpha-110 identity')
