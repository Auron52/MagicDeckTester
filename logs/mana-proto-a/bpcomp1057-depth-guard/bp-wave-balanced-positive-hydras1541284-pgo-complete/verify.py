#!/usr/bin/env python3
"""Check the PGO binary reproduces the known Hydras closure."""

import gzip
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
BASE = HERE.parent / 'bp-wave-balanced-positive-all69-1541000-complete'
OLD = HERE.parent / 'full-alpha-bloom-1541000-complete'
meta = json.loads((HERE / 'meta.json').read_text())
manifest = json.loads((HERE / 'manifest.json').read_text())
population = json.load(gzip.open(BASE / 'all-games.json.gz', 'rt'))
old_population = json.load(gzip.open(OLD / 'all-games.json.gz', 'rt'))
assert meta['source_tree'] == 'b686d64021ee8da4d445dd80f13f443af61205f5'
assert meta['binary_sha256'] == 'ebc9fe9587c6d6acd8831b7d6ef89b28e7ba209dc5ccf5e9051ce4ed59f79a0d'
assert meta['flags']['MTG_BP_WAVE_RESERVE_PCT'] == '10'
assert len(manifest['jobs']) == 2
assert '=== BATCH done (2 jobs, 2 games) ===' in (HERE / 'batch.out').read_text()
assert '[fd-diverge]' not in (HERE / 'batch.err').read_text()
for job in manifest['jobs']:
    arm = job['name'].split('__', 1)[0]
    assert arm in ('old', 'trial')
    assert job['seed'] == job['game_index'] == 1541284 and job['games'] == 1
    win = (HERE / 'wins' / (job['name'] + '.wins')).read_text().split()
    units = (HERE / 'wins' / (job['name'] + '.units')).read_text().split()
    assert win[0] == units[0] == '1541284'
    expected = (old_population['Hydras']['old']['1541284'] if arm == 'old'
                else population['Hydras']['1541284'])
    assert (int(win[1]), win[2], int(units[1])) == \
           tuple(expected[key] for key in ('wt', 'digest', 'units'))
print('verified: PGO original and A both win Hydras 1541284 on T6')
