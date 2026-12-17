#!/usr/bin/env python3
"""Require a real Jorn attack in the candidate's K8 Snow cohort."""
import json
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
jobs = json.loads(pathlib.Path(sys.argv[2]).read_text())['jobs']
assert len(jobs) == 15 and len({job['name'] for job in jobs}) == 15
assert all(job['games'] == 1 and job['duel']['a_nc_k'] == job['duel']['b_nc_k'] == 8 for job in jobs)
hits = []
for job in jobs:
    name, gi = job['name'], job['game_index']
    assert (root / f'{name}.wins').is_file(), f'missing .wins: {name}'
    path = root / 'trace' / f'{name}_gi{gi}_duel.json'
    trace = json.loads(path.read_text())
    side = trace['sides']['B']
    expected = job['duel']['seed'], job['duel']['game_index']
    assert (side['seed'], side['gameIndex']) == expected, f'wrong B deal: {name}'
    attacks = [step for step in trace['steps']
               if step.get('kind') == 'DECLARE_ATTACK' and step.get('actor') == 'B'
               and 'Jorn, God of Winter' in step.get('text', '')]
    if attacks:
        hits.append((name, expected, [step['round'] for step in attacks]))
        print(f'{name}: {len(attacks)} Jorn attacks, B deal={expected}, rounds={hits[-1][2]}')
print(f'candidate_games={len(jobs)} games_with_jorn_attack={len(hits)}')
if not hits:
    raise SystemExit('no actual Jorn attack in candidate K8 Snow cohort')
print('PASS: actual Jorn attack trigger route covered')
