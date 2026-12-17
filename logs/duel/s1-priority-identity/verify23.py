#!/usr/bin/env python3
"""Require exact goldfish/control .wins parity for a 23-job S1 child gate."""

import hashlib
import json
import sys
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
MANIFEST = ROOT / 'build/scratch/duel/s0/m/id.json'
assert hashlib.sha256(MANIFEST.read_bytes()).hexdigest() == \
    '1ee1a53cea0895f8ef37761c855e778ac6143696a3524871c9e305a545ca3139'
assert len(sys.argv) == 3, 'usage: verify23.py BASE_DIR CANDIDATE_DIR'
base, candidate = (Path(arg) for arg in sys.argv[1:])
names = [job['name'] + '.wins' for job in json.loads(MANIFEST.read_text())['jobs']]
expected = set(names)
assert len(names) == len(expected) == 23
for label, directory in [('base', base), ('candidate', candidate)]:
    assert (directory / 'DONE').read_text().strip() == 'rc=0', f'{label} batch incomplete'
    actual = {p.name for p in directory.glob('*.wins')}
    assert actual == expected, f'{label}: missing={sorted(expected-actual)}, extra={sorted(actual-expected)}'
    assert all((directory / name).stat().st_size for name in names), f'{label}: empty wins file'
changed = [name for name in names if (base / name).read_bytes() != (candidate / name).read_bytes()]
assert not changed, f'changed .wins: {changed}'
print('PASS: 23/23 exact goldfish/control .wins files')
