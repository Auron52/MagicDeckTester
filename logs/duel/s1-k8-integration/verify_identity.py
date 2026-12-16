#!/usr/bin/env python3
"""Require exact goldfish/control identity for the S1 K8 integration."""
import hashlib
import json
from pathlib import Path

R = Path('/workspaces/MagicDeckTester')
O = R / 'build/scratch/duel/s1_k8_integration/id'
M = R / 'build/scratch/duel/s0/m/id.json'
assert hashlib.sha256(M.read_bytes()).hexdigest() == '1ee1a53cea0895f8ef37761c855e778ac6143696a3524871c9e305a545ca3139'
names = [j['name'] for j in json.loads(M.read_text())['jobs']]
assert len(names) == len(set(names)) == 23
expected = {name + '.wins' for name in names}
for arm in ('base', 'candidate'):
    d = O / arm
    assert (d / 'DONE').read_text().strip() == 'rc=0', f'{arm} batch failed'
    actual = {p.name for p in d.glob('*.wins')}
    assert actual == expected, f'{arm}: missing={sorted(expected-actual)}, extra={sorted(actual-expected)}'
    assert all((d / name).stat().st_size for name in expected), f'{arm}: empty wins file'
changed = [name for name in sorted(expected) if (O / 'base' / name).read_bytes() != (O / 'candidate' / name).read_bytes()]
assert not changed, f'changed .wins: {changed}'
print('PASS: 23/23 exact goldfish/control .wins files')
