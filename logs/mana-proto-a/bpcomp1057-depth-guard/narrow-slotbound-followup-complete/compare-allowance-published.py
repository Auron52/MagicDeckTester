#!/usr/bin/env python3
"""Compare the archived allowance published arm with the published original, published prior A and slim A."""

import gzip
import importlib.util
import json
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location('a', HERE / 'analyze-pure-sidecar-published.py')
a = importlib.util.module_from_spec(spec)
spec.loader.exec_module(a)
NEW = HERE / 'published_allowance_p50'
new = json.load(gzip.open(NEW / 'all-games.json.gz', 'rt'))
prior = json.load(gzip.open(a.PUBLISHED / 'all-games.json.gz', 'rt'))
slim = json.load(gzip.open(HERE / 'published_slim_sidecar_sidecar/all-games.json.gz', 'rt'))
sc = a.score
out = []


def stats(name, get):
    earlier, later, net = 0, [], {}
    for deck in sorted(prior):
        total = 0
        for seed, old in prior[deck]['old'].items():
            shift = sc(get(deck, seed)) - sc(old['wt'])
            total += shift
            earlier += shift < 0
            if shift > 0:
                later.append((deck, seed, old['wt'], get(deck, seed)))
        if total:
            net[deck] = total
    out.append(f'{name}: earlier {earlier} later {len(later)} {later}')
    out.append(f'  nonzero deck nets vs original: {net}')


stats('prior A (published)', lambda d, s: prior[d]['trial'][s]['wt'])
stats('slim A sidecar', lambda d, s: slim[d][s]['wt'])
stats('allowance p50', lambda d, s: new[d][s]['wt'])
lost, gained = [], []
for deck in prior:
    for seed, old in prior[deck]['old'].items():
        s_e = sc(slim[deck][seed]['wt']) < sc(old['wt'])
        n_e = sc(new[deck][seed]['wt']) < sc(old['wt'])
        if s_e and (not n_e or sc(new[deck][seed]['wt']) > sc(slim[deck][seed]['wt'])):
            lost.append((deck, seed))
        if n_e and not s_e:
            gained.append((deck, seed, old['wt'], slim[deck][seed]['wt'], new[deck][seed]['wt']))
out.append(f'slim-A earlier gains lost or weakened by allowance: {lost}')
out.append(f'new earlier gains (allowance only): {gained}')
units = lambda rows: sum(g['units'] for d in rows for g in rows[d].values())
orig_units = sum(g['units'] for d in prior for g in prior[d]['old'].values())
meter = {}
for line in gzip.open(NEW / 'batch.err.gz', 'rt'):
    if line.startswith('[aug-allow]'):
        for key, value in re.findall(r'(\w+)=(\d+)', line):
            if key in ('units', 'allow', 'base', 'scopes', 'refused'):
                meter[key] = meter.get(key, 0) + int(value)
out.append(f'units: original {orig_units} slim A {units(slim)} allowance {units(new)}')
out.append(f'allowance meter totals: {meter}')
out.append(f"  base vs original {100 * (meter['base'] / orig_units - 1):+.3f}%, "
           f"total vs original {100 * (units(new) / orig_units - 1):+.3f}%, "
           f"slim A total vs original {100 * (units(slim) / orig_units - 1):+.3f}%")
result = json.loads((NEW / 'result.json').read_text())
out.append(f"classification {result['classification']} fd_only_trial {result['fd_only_trial']}")
(NEW / 'compare.txt').write_text('\n'.join(out) + '\n')
print('\n'.join(out))
