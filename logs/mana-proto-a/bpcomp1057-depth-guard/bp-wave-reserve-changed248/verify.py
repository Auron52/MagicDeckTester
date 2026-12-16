#!/usr/bin/env python3
"""Verify all raw rows and selection scope of the PGO wave-reserve screen."""

import gzip
import hashlib
import importlib.util
import json
import re
import tarfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
RUNNER = HERE.parent / 'run-bp-wave-reserve-changed.py'
spec = importlib.util.spec_from_file_location('wave_reserve_runner', RUNNER)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
jobs, selected_expected = module.selected()


def files(path):
    with tarfile.open(path) as archive:
        return {m.name: archive.extractfile(m).read() for m in archive if m.isfile()}


raw = files(HERE / 'runs.tar.gz')
prefix = 'bp-wave-reserve-changed248/'
meta = json.loads(raw[prefix + 'meta.json'])
assert meta['status'] == 'COMPLETE'
assert meta['source_commit'] == 'f1f6e1657'
assert meta['source_tree'] == '0d2af815131be59773862130b028ee2fa53e0230'
assert meta['binary_sha256'] == '96fd4dfd04d35b4c2beb582581fe596e9e403b999c6c55f0a0ad1a18c5d68958'
assert len(jobs) == 248 and meta['expected'] == selected_expected

for pct, cpu in ((0, 408155), (10, 412410)):
    arm = f'reserve{pct}'
    base = prefix + arm + '/'
    record = meta['arms'][arm]
    assert record['status'] == 'COMPLETE' and record['exit'] == 0
    assert record['fd_count'] == 0 and record['cpu_ms'] == cpu
    assert len(record['rows']) == 248
    assert record['flags']['MTG_BP_WAVE_RESERVE_PCT'] == str(pct)
    assert record['flags']['MTG_AUGMENT_WALK_CUT'] == '0'
    assert hashlib.sha256(raw[base + 'manifest.json']).hexdigest() == record['manifest_sha256']
    out = raw[base + 'batch.out'].decode()
    err = raw[base + 'batch.err']
    assert '=== BATCH done (248 jobs, 248 games) ===' in out
    assert sum(map(int, re.findall(r'\bcpu=(\d+)', out))) == cpu
    assert b'[fd-diverge]' not in err
    for name, row in record['rows'].items():
        arm_name = name.replace('trial__', f'trial__reserve{pct}__', 1)
        wins = raw[base + 'wins/' + arm_name + '.wins'].decode().split()
        units = raw[base + 'wins/' + arm_name + '.units'].decode().split()
        assert row == {'win_turn': int(wins[1]), 'digest': wins[2], 'units': int(units[1])}, name

off = meta['arms']['reserve0']['rows']
on = meta['arms']['reserve10']['rows']
fresh = [name for name, item in selected_expected.items()
         if item['population'] == 'full-alpha-bloom-1541000-complete']
assert len(fresh) == 38
for name in fresh:
    prior = selected_expected[name]['trial']
    assert off[name] == {'win_turn': prior['wt'], 'digest': prior['digest'],
                         'units': prior['units']}, name
changed = {name for name in off if off[name] != on[name]}
assert changed == {'trial__Hydras_1541284', 'trial__NivMizzetCombo_1525603'}
assert off['trial__Hydras_1541284']['win_turn'] == 7
assert on['trial__Hydras_1541284'] == {
    'win_turn': 6, 'digest': '912008e578e5db59', 'units': 76366}
assert off['trial__NivMizzetCombo_1525603']['win_turn'] == 6
assert on['trial__NivMizzetCombo_1525603'] == {
    'win_turn': 6, 'digest': off['trial__NivMizzetCombo_1525603']['digest'], 'units': 163899}
print('wave-reserve 248-game archive verified')
