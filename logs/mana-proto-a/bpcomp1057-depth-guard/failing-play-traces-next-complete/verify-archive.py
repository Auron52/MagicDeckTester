#!/usr/bin/env python3
"""Check the two paired finite-budget traces against published game rows."""

import gzip
import hashlib
import json
import tarfile
from pathlib import Path


HERE = Path(__file__).resolve().parent
BASE = HERE.parent
ARCHIVES = {'Dragonstorm': 'full-shipped-1534000-complete',
            'JumboCactuar': 'full-shipped-1533000-complete'}


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def files(path):
    with tarfile.open(path, 'r:gz') as stream:
        return {item.name: stream.extractfile(item).read().decode()
                for item in stream.getmembers() if item.isfile()}


def phase(row):
    return {'turn': row['turn'], 'phase': row['phase'],
            'actions': [a['type'] + ':' + a.get('cardName', '') for a in row['actions']]}


def main():
    manifest = json.loads((HERE / 'manifest.json').read_text())
    meta = json.loads((HERE / 'meta.json').read_text())
    comparisons = json.loads((HERE / 'comparisons.json').read_text())
    wins = files(HERE / 'wins.tar.gz')
    traces = files(HERE / 'traces.tar.gz')
    assert meta['engine_exit'] == 0 and meta['status'] == 'ENGINE_COMPLETE'
    assert sha256(HERE / 'manifest.json') == meta['manifest_sha256']
    assert len(manifest['jobs']) == 4 and len(wins) == 8 and len(traces) == 4
    assert len(comparisons) == 2 and set(meta['seeds']) == {row['seed'] for row in comparisons}
    assert '[fd-diverge]' not in gzip.open(HERE / 'batch.err.gz', 'rt').read()
    jobs = {(job['name'].split('__', 1)[0], job['deck']): job for job in manifest['jobs']}
    assert len(jobs) == 4
    for comparison in comparisons:
        deck, seed = comparison['deck'], comparison['seed']
        archive = BASE / ARCHIVES[deck]
        assert sha256(archive / 'manifest.json') == meta['source_manifests_sha256'][ARCHIVES[deck]]
        with gzip.open(archive / 'all-games.json.gz', 'rt') as stream:
            published = json.load(stream)[deck]
        trace_by_arm = {}
        for arm in ('old', 'trial'):
            matching = [job for job in manifest['jobs'] if job['name'].startswith(arm + '__' + deck + '_')]
            assert len(matching) == 1
            job = matching[0]
            name = job['name']
            assert job['seed'] == job['game_index'] == seed and job['games'] == 1
            win_seed, turn, digest = wins[f'wins/{name}.wins'].split()
            unit_seed, units = wins[f'wins/{name}.units'].split()
            assert win_seed == unit_seed == str(seed)
            expected = published[arm][str(seed)]
            assert (int(turn), digest, int(units)) == (expected['wt'], expected['digest'], expected['units'])
            trace = json.loads(traces[f'traces/{name}_gi{seed}.json'])
            assert trace['seed'] == seed
            assert trace['result']['turn'] == (int(turn) if int(turn) > 0 else None)
            trace_by_arm[arm] = trace
        old, trial = trace_by_arm['old'], trace_by_arm['trial']
        assert comparison['opening_hand_equal'] == (old['openingHand'] == trial['openingHand'])
        assert comparison['old_win_turn'] == old['result']['turn']
        assert comparison['trial_win_turn'] == trial['result']['turn']
        first = next((i for i, (a, b) in enumerate(zip(old['turns'], trial['turns']))
                      if phase(a) != phase(b)), None)
        assert first is not None
        assert comparison['first_action_divergence'] == {
            'phase_index': first, 'old': phase(old['turns'][first]),
            'trial': phase(trial['turns'][first])}
    print('PASS: four game rows, traces and first action differences match published blocks')


if __name__ == '__main__':
    main()
