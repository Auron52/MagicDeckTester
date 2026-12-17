#!/usr/bin/env python3
"""Require Guide and Ulamog attack triggers in source-pinned batch replays."""
import json
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
manifest = pathlib.Path(sys.argv[2])
jobs = json.loads(manifest.read_text())['jobs']
assert len(jobs) == 3 and len({job['name'] for job in jobs}) == 3
assert all(job['games'] == 1 and job['duel']['a_nc_k'] == job['duel']['b_nc_k'] == 8 for job in jobs)
guide = 0
ulamog = 0
for job in jobs:
    name = job['name']
    gi = job['game_index']
    assert (root / f'{name}.wins').is_file(), f'missing .wins: {name}'
    path = root / 'trace' / f'{name}_gi{gi}_duel.json'
    trace = json.loads(path.read_text())
    side = trace['sides']['B']
    expected = job['duel']['seed'], job['duel']['game_index']
    assert (side['seed'], side['gameIndex']) == expected, f'wrong B deal: {name}'
    attacks = [step for step in trace['steps']
               if step.get('kind') == 'DECLARE_ATTACK' and step.get('actor') == 'B']
    if 'onedropburn' in name:
        hit = [step for step in attacks if 'Goblin Guide' in step.get('text', '')]
        guide += len(hit)
    else:
        hit = [step for step in attacks if 'Ulamog, the Ceaseless Hunger' in step.get('text', '')]
        rounds = {step['round'] for step in hit}
        exiles = [step for step in trace['steps']
                  if step.get('kind') == 'SYNC' and step.get('actor') == 'A'
                  and 'exile-top 20' in step.get('text', '')
                  and step.get('round') in rounds]
        if hit and not exiles:
            raise SystemExit(f'Ulamog attacked without matched exile-top 20: {name}')
        ulamog += len(hit)
    print(f'{name}: {len(hit)} matching attacks; B seed={expected[0]} game_index={expected[1]}')
if not guide or not ulamog:
    raise SystemExit(f'missing trigger coverage: Guide={guide}, Ulamog={ulamog}')
print(f'PASS: Guide attacks={guide}; Ulamog attacks={ulamog} with exile-top 20')
