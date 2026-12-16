#!/usr/bin/env python3
"""Check the corrected guard against the published Goblins witness."""

import gzip
import hashlib
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
BASE = HERE.parent / 'full-b24-1526000-complete'
meta = json.loads((HERE / 'meta.json').read_text())
manifest = json.loads((HERE / 'manifest.json').read_text())
population = json.load(gzip.open(BASE / 'all-games.json.gz', 'rt'))
assert meta['source_tree'] == 'b686d64021ee8da4d445dd80f13f443af61205f5'
assert meta['binary_sha256'] == 'ebc9fe9587c6d6acd8831b7d6ef89b28e7ba209dc5ccf5e9051ce4ed59f79a0d'
assert meta['flags']['MTG_BP_WAVE_RESERVE_PCT'] == '10'
assert meta['flags']['MTG_AUGMENT_WALK_CUT'] == '0'
assert len(manifest['jobs']) == 2
assert '=== BATCH done (2 jobs, 2 games) ===' in (HERE / 'batch.out').read_text()
assert '[fd-diverge]' not in (HERE / 'batch.err').read_text()
for job in manifest['jobs']:
    arm = job['name'].split('__', 1)[0]
    assert arm in ('old', 'trial')
    assert job['seed'] == job['game_index'] == 1526322 and job['games'] == 1
    win = (HERE / 'wins' / (job['name'] + '.wins')).read_text().split()
    units = (HERE / 'wins' / (job['name'] + '.units')).read_text().split()
    assert win[0] == units[0] == '1526322'
    published = population['Goblins'][arm]['1526322']
    assert (int(win[1]), win[2], int(units[1])) == \
           (published['wt'], published['digest'], published['units'])
print('verified: Goblins 1526322 stays original T3 and A T4 with exact published rows')
