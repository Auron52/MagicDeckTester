#!/usr/bin/env python3
"""Strict M1 split/in-process parity across ten identical K8 games.

usage: verify_parity20.py OUTPUT_DIR
"""
import json
import re
import sys
from pathlib import Path

assert len(sys.argv) == 2
here = Path(sys.argv[1])
jobs = json.loads((here / 'manifest.json').read_text())['jobs']
expected = {job['name']: job for job in jobs}
assert len(jobs) == len(expected) == 20
assert (here / 'batch.DONE').is_file() and (here / 'batch.DONE').read_text().strip() == 'rc=0', \
       'parity batch incomplete'
assert {p.stem for p in here.glob('*.wins')} == set(expected), '20 .wins files required'

keys = {name.removesuffix('__inproc').removesuffix('__split') for name in expected}
assert len(keys) == 10
for key in keys:
    left, right = expected[key + '__inproc'], expected[key + '__split']
    a, b = json.loads(json.dumps(left)), json.loads(json.dumps(right))
    a['name'] = b['name'] = key
    a.pop('weight', None); b.pop('weight', None)
    b['duel'].pop('proc', None)
    assert a == b, f'paired manifest differs: {key}'
    assert (here / (key + '__inproc.wins')).read_bytes() == \
           (here / (key + '__split.wins')).read_bytes(), f'.wins parity differs: {key}'

rows = {}
gaps = {}
dev = {}
kv_pattern = re.compile(r'([a-z_]+)=([^ ]+)')
for line in (here / 'batch.err').read_text(errors='replace').splitlines():
    if line.startswith('[duel] '):
        kv = dict(kv_pattern.findall(line))
        name = kv.get('job')
        if name not in expected:
            continue
        needed = ('gi', 'winner', 'round', 'a_life', 'b_life', 'a_digest', 'b_digest', 'msgs', 'blocks', 'parity')
        assert all(field in kv for field in needed), f'incomplete [duel] row: {name}'
        assert int(kv['gi']) == expected[name]['game_index'], f'wrong game index: {name}'
        assert kv['parity'] in ('ok', 'forced'), f'bad parity flag: {name}'
        row = tuple(kv[field] for field in needed)
        assert name not in rows or rows[name] == row, f'conflicting duplicate [duel] row: {name}'
        rows[name] = row
    elif line.startswith('[duel-split] '):
        kv = dict(kv_pattern.findall(line))
        name = kv.get('job')
        if name in expected:
            assert name.endswith('__split'), f'non-split gap row: {name}'
            assert kv.get('gaps') == '0', f'split gaps: {name}: {kv.get("gaps")}'
            gaps[name] = gaps.get(name, 0) + 1
    elif line.startswith('[duel-dev] '):
        match = re.match(r'^\[duel-dev\] job=(\S+) (.*)$', line)
        if match and match.group(1) in expected:
            dev.setdefault(match.group(1), []).append(match.group(2))

assert set(rows) == set(expected), f'[duel] coverage {len(rows)}/20'
assert set(gaps) == {key + '__split' for key in keys} and all(n == 1 for n in gaps.values()), \
       f'split gap-line coverage {len(gaps)}/10'
for key in sorted(keys):
    assert rows[key + '__inproc'] == rows[key + '__split'], f'[duel] field parity differs: {key}'
    assert dev.get(key + '__inproc') and dev.get(key + '__split'), f'missing forecast lines: {key}'
    assert dev[key + '__inproc'] == dev[key + '__split'], f'forecast parity differs: {key}'
print('PASS: 10/10 matched .wins, [duel] fields and forecast lines; 10/10 zero-gap split rows')
