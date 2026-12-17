#!/usr/bin/env python3
"""Strict 60-pair K8 Anti-Lifegain report for combined Force versus exact-source control."""
import csv
import json
import math
import re
from pathlib import Path

root = Path('/workspaces/MagicDeckTester')
run = root / 'build/scratch/duel/m1_force_final_ci_fix_ab'
candidate = run / 'candidate'
base = run / 'control'
jobs = json.loads((run / 'manifest.json').read_text())['jobs']
expected = {job['name']: job for job in jobs}
assert len(jobs) == len(expected) == 60

kv_pattern = re.compile(r'(\w+)=(\S+)')
required = {'job', 'gi', 'winner', 'round', 'parity', 'a_cpu_ms', 'b_cpu_ms', 'a_digest', 'b_digest'}


def rows(paths):
    found = {}
    for path in paths:
        assert path.is_file(), f'missing log: {path}'
        with path.open(errors='replace') as stream:
            for line in stream:
                if not line.startswith('[duel] '):
                    continue
                kv = dict(kv_pattern.findall(line))
                name = kv.get('job', '')
                if name not in expected:
                    continue
                assert required <= kv.keys(), f'incomplete [duel] row: {name}'
                assert kv['winner'] in ('A', 'B', 'none'), f'invalid winner: {name}'
                assert kv['parity'] in ('ok', 'forced'), f'invalid parity: {name}'
                assert int(kv['gi']) == expected[name]['game_index'], f'wrong game index: {name}'
                row = {'winner': kv['winner'], 'round': int(kv['round']),
                       'cpu_ms': int(kv['a_cpu_ms']) + int(kv['b_cpu_ms']),
                       'a_digest': kv['a_digest'], 'b_digest': kv['b_digest'],
                       'parity': kv['parity']}
                assert name not in found or found[name] == row, f'conflicting duplicate: {name}'
                found[name] = row
    assert set(found) == set(expected), f'[duel] coverage {len(found)}/60; missing={sorted(set(expected)-set(found))}'
    return found


def verify_wins(directory, found):
    for name, job in expected.items():
        path = directory / f'{name}.wins'
        assert path.is_file(), f'missing .wins: {path}'
        fields = path.read_text().split()
        assert len(fields) == 3, f'bad .wins row: {name}'
        assert fields[0] == str(job['game_index']), f'.wins game index mismatch: {name}'
        win_turn = found[name]['round'] if found[name]['winner'] == 'A' else -1
        assert fields[1] == str(win_turn), f'.wins winner/round mismatch: {name}'
        assert re.fullmatch(r'[0-9a-f]{16}', fields[2]), f'bad digest: {name}'


assert (candidate / 'batch.DONE').is_file() and (candidate / 'batch.DONE').read_text().strip() == 'rc=0', \
       'candidate batch incomplete'
assert (base / 'batch.DONE').is_file() and (base / 'batch.DONE').read_text().strip() == 'rc=0', \
       'control batch incomplete'
old = rows([base / 'batch.err'])
new = rows([candidate / 'batch.err'])
verify_wins(base, old)
verify_wins(candidate, new)
assert {p.stem for p in candidate.glob('*.wins')} == set(expected), 'unexpected candidate .wins'
assert {p.stem for p in base.glob('*.wins')} == set(expected), 'unexpected control .wins'

data = []
for name in sorted(expected):
    n, o = new[name], old[name]
    data.append({'job': name, 'new_winner': n['winner'], 'old_winner': o['winner'],
                 'new_round': n['round'], 'old_round': o['round'],
                 'new_cpu_ms': n['cpu_ms'], 'old_cpu_ms': o['cpu_ms'],
                 'flip': int(n['winner'] == 'A') - int(o['winner'] == 'A')})
with (run / 'pairs.csv').open('w', newline='') as out:
    writer = csv.DictWriter(out, fieldnames=list(data[0]))
    writer.writeheader()
    writer.writerows(data)

n = len(data)
diff = [row['flip'] for row in data]
mean = sum(diff) / n
se = math.sqrt(sum((d-mean)**2 for d in diff) / (n-1) / n)
new_wins = sum(row['new_winner'] == 'A' for row in data)
old_wins = sum(row['old_winner'] == 'A' for row in data)
new_cpu = sum(row['new_cpu_ms'] for row in data)
old_cpu = sum(row['old_cpu_ms'] for row in data)
print(f'FINAL: {n}/60 matched K8 Anti-Lifegain jobs; exact .wins/[duel] coverage; control source tree pinned')
print(f'EE wins candidate/base={new_wins}/{old_wins}; delta={100*mean:+.2f}pp '
      f'paired 95%CI=[{100*(mean-1.96*se):+.2f},{100*(mean+1.96*se):+.2f}]pp')
print(f'flips to EE/opponent={diff.count(1)}/{diff.count(-1)}; '
      f'candidate/base duel CPU={new_cpu/max(old_cpu,1):.2f}x')
print('per-pair details: pairs.csv')
