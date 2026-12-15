#!/usr/bin/env python3
"""Verify the two isolated emission-gate probes against published rows."""

import gzip
import json
import tarfile
from pathlib import Path


HERE = Path(__file__).resolve().parent
COMMITS = {
    'selection_only': ('4ff8709e3b0f388ed54694f4f3859f5e9dd54711',
                       '3deb905a8345132d63de5357f989961dca0faa9c'),
    'full_bound': ('f2ca6a7a6c06743050e54bda06a606db6bf3712c',
                   '8d43fbae457437c094b4bfae713c4e4ccb664097'),
}
FULL_TURNS = {1524116: 4, 1524344: 7, 1525305: 4, 1525413: 5,
              1525080: 8, 1525752: 4, 1526322: 3, 1533539: 6,
              1534607: 4, 1534904: 7}


def verify_phase(phase):
    root = HERE / phase
    meta = json.loads((root / 'meta.json').read_text())
    assert (meta['source_commit'], meta['source_tree']) == COMMITS[phase]
    assert len(meta['expected']) == 10
    for arm in ('a_default', 'a_emit_gate_pay'):
        jobs = json.loads((root / arm / 'manifest.json').read_text())['jobs']
        assert len(jobs) == 10
        result = meta['arms'][arm]
        assert result['exit'] == 0 and result['fd_count'] == 0
        with gzip.open(root / arm / 'batch.err.gz', 'rt') as f:
            assert '[fd-diverge]' not in f.read()
        with tarfile.open(root / arm / 'wins.tar.gz', 'r:gz') as tar:
            for job in jobs:
                name = job['name']
                wins = tar.extractfile('wins/' + name + '.wins').read().decode().split()
                units = tar.extractfile('wins/' + name + '.units').read().decode().split()
                row = {'win_turn': int(wins[1]), 'digest': wins[2], 'units': int(units[1])}
                assert row == result['rows'][name]
                canonical = 'trial' + name.removeprefix(arm)
                published = meta['expected'][canonical]['trial']
                if arm == 'a_default' or phase == 'selection_only':
                    assert (row['win_turn'], row['digest'], row['units']) == (
                        published['wt'], published['digest'], published['units'])
                else:
                    assert row['win_turn'] == FULL_TURNS[job['seed']]


if __name__ == '__main__':
    for phase_name in COMMITS:
        verify_phase(phase_name)
    print('PASS: two 10-seed paired probes reconcile with archived rows and publication')
