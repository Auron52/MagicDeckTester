#!/usr/bin/env python3
"""Ulamog-only fixture coverage (Claude 2026-12-17).

The Guide/Ulamog attack probe's two historical Cyclone seeds (set3) no longer reach an Ulamog, the
Ceaseless Hunger attack under the current engine: the candidate's play departs from set3 on turn 1, and
~930 current K8 duels (K16 extension + final-capture base arm) carry no exile-top 20 at all. This probe
puts Ulamog on B's battlefield with the duel `b_start_perms` fixture, then requires, in EVERY job's
merged batch replay, the same evidence verify_trigger_coverage.py requires: a B DECLARE_ATTACK naming
Ulamog, the Ceaseless Hunger and an A SYNC carrying `exile-top 20` in that round.
"""
import json
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
jobs = json.loads(pathlib.Path(sys.argv[2]).read_text())['jobs']
assert len(jobs) == 3 and len({job['name'] for job in jobs}) == 3
assert all(job['games'] == 1 and job['duel']['a_nc_k'] == job['duel']['b_nc_k'] == 8 for job in jobs)
assert all(job['duel'].get('b_start_perms') == ['Ulamog, the Ceaseless Hunger'] for job in jobs)
bad = []
for job in jobs:
    name, gi = job['name'], job['game_index']
    assert (root / f'{name}.wins').is_file(), f'missing .wins: {name}'
    trace = json.loads((root / 'trace' / f'{name}_gi{gi}_duel.json').read_text())
    side = trace['sides']['B']
    expected = job['duel']['seed'], job['duel']['game_index']
    assert (side['seed'], side['gameIndex']) == expected, f'wrong B deal: {name}'
    steps = trace['steps']
    hit = [s for s in steps if s.get('kind') == 'DECLARE_ATTACK' and s.get('actor') == 'B'
           and 'Ulamog, the Ceaseless Hunger' in s.get('text', '')]
    matched = sorted({s['round'] for s in hit} & {s.get('round') for s in steps
                     if s.get('kind') == 'SYNC' and s.get('actor') == 'A' and 'exile-top 20' in s.get('text', '')})
    print(f'{name}: {len(hit)} Ulamog attacks, exile-top 20 matched in rounds {matched}; '
          f'B seed={expected[0]} game_index={expected[1]}')
    if not hit or len(matched) != len({s['round'] for s in hit}):
        bad.append(name)
if bad:
    raise SystemExit(f'Ulamog fixture coverage missing: {bad}')
print('PASS: every fixture job has Ulamog attacks, each with a matched exile-top 20')
