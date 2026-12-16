#!/usr/bin/env python3
"""Verify every fresh later-game trace against the published full population."""
import gzip
import json
from pathlib import Path
import tarfile

HERE = Path(__file__).resolve().parent
FULL = HERE.parent / 'full-candidate-combined-1536000-complete/all-games.json.gz'
with gzip.open(FULL, 'rt') as f:
    population = json.load(f)
manifest = json.loads((HERE / 'manifest.json').read_text())
meta = json.loads((HERE / 'meta.json').read_text())
expected = json.loads((HERE / 'comparisons.json').read_text())
assert meta['engine_exit'] == 0 and len(manifest['jobs']) == 12
assert '=== BATCH done (12 jobs, 12 games) ===' in (HERE / 'batch.out').read_text()

rows = {}
with tarfile.open(HERE / 'wins.tar.gz', 'r:gz') as wins, tarfile.open(HERE / 'traces.tar.gz', 'r:gz') as traces:
    for job in manifest['jobs']:
        name, seed = job['name'], job['seed']
        deck = name.split('__', 1)[1].split('_hasteship')[0]
        arm = name.split('__', 1)[0]
        assert job['games'] == 1 and arm in ('old', 'trial')
        wr = wins.extractfile(f'wins/{name}.wins').read().decode().split()
        ur = wins.extractfile(f'wins/{name}.units').read().decode().split()
        assert int(wr[0]) == int(ur[0]) == seed
        wt, digest, units = int(wr[1]), wr[2], int(ur[1])
        pub = population[deck][arm][str(seed)]
        assert (wt, digest, units) == (pub['wt'], pub['digest'], pub['units']), name
        trace = json.load(traces.extractfile(f'traces/{name}_gi{seed}.json'))
        assert trace['seed'] == seed and trace['result']['turn'] == wt
        rows[(seed, arm)] = {'deck': deck, 'wt': wt, 'units': units, 'trace': trace}

def actions(phase):
    return [f"{a['type']}:{a.get('cardName', '')}" for a in phase['actions']]

actual = []
for seed in sorted(meta['seeds']):
    old, trial = rows[(seed, 'old')], rows[(seed, 'trial')]
    a, b = old['trace'], trial['trace']
    assert old['deck'] == trial['deck'] and a['openingHand'] == b['openingHand']
    assert [(x['attempt'], x['kept']) for x in a['mulliganSequence']] == [
        (x['attempt'], x['kept']) for x in b['mulliganSequence']]
    first = None
    for i, (pa, pb) in enumerate(zip(a['turns'], b['turns'])):
        assert (pa['turn'], pa['phase']) == (pb['turn'], pb['phase'])
        if pa['actions'] != pb['actions']:
            first = {'phase_index': i, 'turn': pa['turn'], 'phase': pa['phase'],
                     'old_actions': actions(pa), 'trial_actions': actions(pb)}
            break
    assert first is not None
    actual.append({'deck': old['deck'], 'seed': seed, 'old_wt': old['wt'],
                   'trial_wt': trial['wt'], 'old_units': old['units'],
                   'trial_units': trial['units'], 'first_action_difference': first})
assert actual == expected
print('OK: 12/12 raw game rows and 6/6 first action differences match the published population')
