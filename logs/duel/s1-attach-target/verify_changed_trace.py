#!/usr/bin/env python3
"""Require targeted traces to reproduce every changed 300-game audit outcome."""

import json
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
O = ROOT / 'build/scratch/duel/s1_attach_target_validation'
T = O / 'changed_trace'
jobs = json.loads((T / 'manifest.json').read_text())['jobs']
names = {job['name'] for job in jobs}
assert len(jobs) == len(names)
assert set((T / 'names.txt').read_text().splitlines()) == names
for arm in ('base', 'candidate'):
    d = T / arm
    assert (d / 'DONE').read_text().strip() == 'rc=0', f'{arm}: trace batch incomplete'
    actual = {p.stem for p in d.glob('*.wins')}
    assert actual == names, f'{arm}: wins missing={sorted(names-actual)}, extra={sorted(actual-names)}'
    for job in jobs:
        name, gi = job['name'], job['game_index']
        assert (d / (name + '.wins')).read_bytes() == (O / arm / (name + '.wins')).read_bytes(), \
            f'{arm}: traced outcome drifted: {name}'
        trace = d / 'trace' / f'{name}_gi{gi}_duel.json'
        assert trace.is_file() and trace.stat().st_size, f'{arm}: missing combined trace: {name}'
print(f'PASS: both frozen binaries reproduced {len(jobs)} changed games with combined traces')
