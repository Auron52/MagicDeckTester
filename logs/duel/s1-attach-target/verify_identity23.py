#!/usr/bin/env python3
"""Require the final S1 candidate to preserve the 23 goldfish/control rows."""

import hashlib
import json
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
MANIFEST = ROOT / 'build/scratch/duel/s0/m/id.json'
BASE = ROOT / 'build/scratch/duel/s1_k8_integration/id/base'
CANDIDATE = ROOT / 'build/scratch/duel/s1_attach_target_validation/id/candidate'
assert hashlib.sha256(MANIFEST.read_bytes()).hexdigest() == '1ee1a53cea0895f8ef37761c855e778ac6143696a3524871c9e305a545ca3139'
names = [job['name'] + '.wins' for job in json.loads(MANIFEST.read_text())['jobs']]
assert len(names) == len(set(names)) == 23
expected = set(names)
for label, directory in [('base', BASE), ('candidate', CANDIDATE)]:
    assert (directory / 'DONE').read_text().strip() == 'rc=0', f'{label} batch incomplete'
    actual = {p.name for p in directory.glob('*.wins')}
    assert actual == expected, f'{label}: missing={sorted(expected-actual)}, extra={sorted(actual-expected)}'
    assert all((directory / name).stat().st_size for name in names), f'{label}: empty wins file'
changed = [name for name in names if (BASE / name).read_bytes() != (CANDIDATE / name).read_bytes()]
assert not changed, f'changed .wins: {changed}'
print('PASS: 23/23 exact goldfish/control .wins files')
