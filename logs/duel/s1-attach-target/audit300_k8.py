#!/usr/bin/env python3
"""Strictly read both 300-game K8 arms and list every changed duel."""

import collections
import json
import re
from pathlib import Path

ROOT = Path('/workspaces/MagicDeckTester')
HERE = ROOT / 'build/scratch/duel/s1_attach_target_validation'
jobs = json.loads((HERE / 'manifest300_k8.json').read_text())['jobs']
expected = {job['name']: job for job in jobs}
assert len(jobs) == len(expected) == 300
expected_wins = {name + '.wins' for name in expected}
fields = ('gi', 'a_seed', 'b_seed', 'a_play', 'parity', 'winner', 'round', 'a_life', 'b_life',
          'a_digest', 'b_digest', 'msgs', 'blocks', 'units')
pattern = re.compile(r'(\w+)=(\S+)')


def read_arm(label):
    path = HERE / label
    assert (path / 'DONE').read_text().strip() == 'rc=0', f'{label}: batch incomplete'
    actual = {p.name for p in path.glob('*.wins')}
    assert actual == expected_wins, f'{label}: missing={sorted(expected_wins - actual)}, extra={sorted(actual - expected_wins)}'
    wins = {name: (path / (name + '.wins')).read_bytes() for name in expected}
    assert all(wins.values()), f'{label}: empty wins file'
    rows = {}
    for line in (path / 'batch.err').read_text(errors='replace').splitlines():
        if not line.startswith('[duel] job='):
            continue
        kv = dict(pattern.findall(line))
        name = kv.get('job')
        assert name in expected, f'{label}: unexpected duel row {name}'
        assert all(field in kv for field in fields), f'{label}: incomplete duel row {name}'
        job = expected[name]
        assert int(kv['gi']) == job['game_index'], f'{label}: wrong game index {name}'
        assert int(kv['a_seed']) == job['seed'], f'{label}: wrong A seed {name}'
        assert int(kv['b_seed']) == job['duel']['seed'], f'{label}: wrong B seed {name}'
        row = tuple(kv[field] for field in fields)
        assert name not in rows or rows[name] == row, f'{label}: conflicting duplicate {name}'
        rows[name] = row
    assert set(rows) == set(expected), f'{label}: duel rows {len(rows)}/300'
    return wins, rows


base_wins, base_rows = read_arm('base')
candidate_wins, candidate_rows = read_arm('candidate')
changed_wins = [name for name in sorted(expected) if base_wins[name] != candidate_wins[name]]
changed_rows = [name for name in sorted(expected) if base_rows[name] != candidate_rows[name]]
print(f'COMPLETE: 300/300 K8 duels per arm; changed wins={len(changed_wins)}, changed deterministic rows={len(changed_rows)}')
print('Changed .wins by opponent:')
for deck, count in sorted(collections.Counter(expected[name]['duel']['deck'] for name in changed_wins).items()):
    print(f'  {deck}: {count}')
for name in sorted(set(changed_wins) | set(changed_rows)):
    print(f'{name}: wins={name in changed_wins} row={name in changed_rows} '
          f'base_wins={base_wins[name].decode(errors="replace").strip()} '
          f'candidate_wins={candidate_wins[name].decode(errors="replace").strip()}')
