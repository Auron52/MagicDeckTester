#!/usr/bin/env python3
"""Audit actual Force choices and later response windows in the paired K8 run."""
import csv
import json
import re
from pathlib import Path

root = Path('/workspaces/MagicDeckTester/build/scratch/duel/m1_force_final_ci_fix_ab')
jobs = json.loads((root / 'manifest.json').read_text())['jobs']
names = {job['name'] for job in jobs}
assert len(jobs) == len(names) == 60
assert (root / 'ALL.DONE').read_text().strip() == 'rc=0', 'paired batch incomplete'
flips = {row['job']: row for row in csv.DictReader((root / 'pairs.csv').open())}
assert set(flips) == names, 'paired report incomplete'
for arm in ('candidate', 'control'):
    directory = root / arm
    for job in jobs:
        name, gi = job['name'], job['game_index']
        assert (directory / f'{name}.wins').is_file(), f'missing {arm} .wins: {name}'
        for side in ('A', 'B'):
            assert (directory / 'trace' / f'{name}_gi{gi}_{side}.json').is_file(), \
                f'missing {arm} trace: {name} game {gi} side {side}'

pattern = re.compile(r'^\[duel-resp\] job=(\S+) gi=(\d+) round=(\d+) by=([AB]) window ([a-z-]+): (.*)$')
windows = []
for line in (root / 'candidate' / 'batch.err').read_text(errors='replace').splitlines():
    match = pattern.match(line)
    if match is not None and match.group(1) in names:
        windows.append((match.group(1), int(match.group(2)), int(match.group(3)),
                        match.group(4), match.group(5), match.group(6)))
selected = [(i, row) for i, row in enumerate(windows)
            if row[4] == 'after-cast' and row[5].startswith('Force of Vigor ')]
print(f'paired_jobs={len(jobs)} traced_sides={4*len(jobs)} candidate_windows={len(windows)}')
print(f'selected_after_cast_force={len(selected)}')
continued = 0
for index, row in selected:
    job, gi, round_num, side, _, action = row
    later = next((other for other in windows[index + 1:]
                  if other[:4] == row[:4]), None)
    flip = flips[job]
    print(f'{job} gi={gi} round={round_num} by={side}: {action}; '
          f'candidate/control={flip["new_winner"]}/{flip["old_winner"]}')
    if later is not None:
        continued += 1
        print(f'  next logged window {later[4]}: {later[5]}')
    else:
        print('  no later logged window in that turn')
print(f'force_then_later_logged_window={continued}')
print('two_window_gate=' + ('candidate_for_trace_review' if continued else 'unmet'))
