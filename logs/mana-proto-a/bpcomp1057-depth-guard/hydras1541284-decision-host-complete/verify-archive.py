#!/usr/bin/env python3
"""Verify Hydras 1541284 play split and isolated search trace."""

import gzip
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
FULL = HERE.parent / 'full-alpha-bloom-1541000-complete'
meta = json.loads((HERE / 'meta.json').read_text())
full_meta = json.loads((FULL / 'meta.json').read_text())
population = json.load(gzip.open(FULL / 'all-games.json.gz', 'rt'))
source_jobs = json.loads((FULL / 'manifest.json').read_text())['jobs']
assert meta['source_tree'] == full_meta['source_tree']
assert meta['binary_sha256'] == full_meta['binary_sha256']
assert meta['seed'] == 1541284 and meta['flags']['MTG_LA_START_ALPHA_PCT'] == '126'
assert meta['fsw_flags']['MTG_FSW_TURN'] == '6'

traces = {}
fsw = {}
for tag in ('play-trace', 'fsw-old', 'fsw-trial'):
    d = HERE / tag
    jobs = json.loads((d / 'manifest.json').read_text())['jobs']
    assert len(jobs) == (2 if tag == 'play-trace' else 1)
    assert f'=== BATCH done ({len(jobs)} jobs, {len(jobs)} games) ===' in (d / 'batch.out').read_text()
    stderr = gzip.open(d / 'batch.err.gz', 'rt').read()
    assert '[fd-diverge]' not in stderr
    if tag.startswith('fsw-'):
        fsw[tag.removeprefix('fsw-')] = [line for line in stderr.splitlines()
                                             if line.startswith('[fsw')]
    for job in jobs:
        arm = job['name'].split('__', 1)[0]
        assert arm in ('old', 'trial') and job['seed'] == job['game_index'] == 1541284
        assert job['games'] == 1
        source = [x for x in source_jobs if x['name'].startswith(f'{arm}__Hydras_alpha_bloom_c')
                  and x['seed'] <= 1541284 < x['seed'] + x['games']]
        assert len(source) == 1
        assert all(job[key] == source[0][key]
                   for key in ('deck', 'profile', 'flags', 'starting_life', 'opponent_heads'))
        win = (d / 'wins' / f"{job['name']}.wins").read_text().split()
        units = (d / 'wins' / f"{job['name']}.units").read_text().split()
        assert win[0] == units[0] == '1541284'
        assert {'wt': int(win[1]), 'digest': win[2], 'units': int(units[1])} == \
               population['Hydras'][arm]['1541284']
        if tag == 'play-trace':
            paths = list((d / 'traces').glob(f'{job["name"]}_gi1541284.json'))
            assert len(paths) == 1
            traces[arm] = json.loads(paths[0].read_text())

old, trial = traces['old']['turns'], traces['trial']['turns']
first = next(i for i, (a, b) in enumerate(zip(old, trial)) if a['actions'] != b['actions'])
assert first == 20 and (old[first]['turn'], old[first]['phase']) == (6, 'MAIN_1')
assert (trial[first]['turn'], trial[first]['phase']) == (6, 'MAIN_1')
old_actions, trial_actions = old[first]['actions'], trial[first]['actions']
prefix = next(i for i, (a, b) in enumerate(zip(old_actions, trial_actions)) if a != b)
assert prefix == 11
assert old_actions[prefix]['cardName'] == 'Nissa, Who Shakes the World'
assert trial_actions[prefix]['cardName'] == 'Search for Tomorrow'
assert old_actions[prefix + 1]['cardName'] == 'Nissa, Who Shakes the World'
assert 'loyalty +1' in old_actions[prefix + 1]['ability']
assert old[21]['phase'] == trial[21]['phase'] == 'COMBAT'
assert old[21]['boardAfter']['opponentLife'] == 0
assert trial[21]['boardAfter']['opponentLife'] == 3
assert traces['old']['result']['turn'] == 6 and traces['trial']['result']['turn'] == 7

assert len(fsw['old']) == len(fsw['trial']) + 1
assert fsw['old'][:-1] == fsw['trial']
assert fsw['old'][-1].startswith('[fsw-wave] T6 d1')
assert 'kill=1' in fsw['old'][-1] and 'after=0' in fsw['old'][-1]
assert 'Nissa, Who Shakes the World' in fsw['old'][-1]
print('verified: T6 Nissa/Forest first split; original-only lethal wave; exact play rows')
