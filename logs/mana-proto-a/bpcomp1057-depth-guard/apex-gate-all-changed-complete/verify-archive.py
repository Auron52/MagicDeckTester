#!/usr/bin/env python3
"""Reconcile archived changed-seed controls against published held-out rows."""

import gzip
import json
import tarfile
from collections import Counter
from pathlib import Path


HERE = Path(__file__).resolve().parent


def read_artifacts(folder, jobs):
    with tarfile.open(folder / 'wins.tar.gz', 'r:gz') as tar:
        rows = {}
        for job in jobs:
            name = job['name']
            wins = tar.extractfile('wins/' + name + '.wins').read().decode().split()
            units = tar.extractfile('wins/' + name + '.units').read().decode().split()
            rows[name] = {'win_turn': int(wins[1]), 'digest': wins[2], 'units': int(units[1])}
    return rows


def verify_collection(label):
    root = HERE / label
    meta = json.loads((root / 'meta.json').read_text())
    assert meta['source_commit'] == '79781f7d26e23225c845f3729208a4f258a41cf2'
    assert meta['source_tree'] == 'a6f717760dfb929bacabc22ca161fe0b5f713f26'
    expected_count = 210 if label == 'all_changed' else 8
    counts = Counter()
    for arm in ('a_default', 'a_gate_apex'):
        manifest = json.loads((root / arm / 'manifest.json').read_text())
        jobs = manifest['jobs']
        assert len(jobs) == expected_count
        rows = read_artifacts(root / arm, jobs)
        result = meta['arms'][arm]
        assert result['exit'] == 0 and result['fd_count'] == 0
        assert rows == result['rows']
        with gzip.open(root / arm / 'batch.err.gz', 'rt') as f:
            stderr = f.read()
        assert stderr.count('[fd-diverge]') == 0
        if label == 'all_changed':
            for name, row in rows.items():
                canonical = 'trial' + name.removeprefix(arm)
                old = meta['expected'][canonical]['old']
                trial = meta['expected'][canonical]['trial']
                if arm == 'a_default':
                    assert (row['win_turn'], row['digest'], row['units']) == (
                        trial['wt'], trial['digest'], trial['units'])
                old_wt = old['wt']
                outcome = 'loss' if row['win_turn'] < 0 else (
                    'earlier' if row['win_turn'] < old_wt else
                    'later' if row['win_turn'] > old_wt else 'tie')
                counts[(arm, outcome)] += 1
    if label == 'all_changed':
        assert [counts[('a_default', x)] for x in ('earlier', 'later', 'tie', 'loss')] == [170, 38, 0, 2]
        assert [counts[('a_gate_apex', x)] for x in ('earlier', 'later', 'tie', 'loss')] == [150, 31, 28, 1]
    return expected_count


if __name__ == '__main__':
    a = verify_collection('all_changed')
    b = verify_collection('eight_seed')
    print(f'PASS: {a} published turn changes and {b} sampled gains reconcile in both arms')
