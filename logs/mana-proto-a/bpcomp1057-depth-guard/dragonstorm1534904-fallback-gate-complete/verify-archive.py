#!/usr/bin/env python3
"""Verify the Dragonstorm fallback trace, per-decision census and budget grid."""

import csv
import gzip
import hashlib
import json
import re
import tarfile
from pathlib import Path


HERE = Path(__file__).resolve().parent
BASELINE = HERE.parent / 'full-shipped-1534000-complete/all-games.json.gz'
SEED = 1534904
EXPECTED_GRID = {
    18: (-1, -1), 20: (7, -1), 24: (7, 7),
    32: (7, 7), 40: (7, 7), 80: (7, 7),
}


def raw(path):
    with tarfile.open(path, 'r:gz') as stream:
        return {item.name: stream.extractfile(item).read().decode()
                for item in stream.getmembers() if item.isfile()}


def game_row(files, job):
    name = job['name']
    seed, turn, digest = files[f'wins/{name}.wins'].split()
    unit_seed, units = files[f'wins/{name}.units'].split()
    assert seed == unit_seed == str(SEED)
    return int(turn), digest, int(units)


def stderr(path):
    data = gzip.open(path / 'batch.err.gz', 'rt').read()
    assert '[fd-diverge]' not in data
    return data


def single_job(group, arm, baseline):
    path = HERE / group / arm
    manifest = json.loads((path / 'manifest.json').read_text())
    assert len(manifest['jobs']) == 1
    job = manifest['jobs'][0]
    assert job['name'].startswith(arm + '__Dragonstorm_')
    assert job['seed'] == job['game_index'] == SEED and job['games'] == 1
    files = raw(path / 'wins.tar.gz')
    assert len(files) == 2
    row = game_row(files, job)
    published = baseline[arm][str(SEED)]
    assert row == (published['wt'], published['digest'], published['units'])
    assert f'{job["name"]}: played=1 ' in (path / 'batch.out').read_text()
    return path, stderr(path)


def main():
    meta = json.loads((HERE / 'meta.json').read_text())
    assert meta['seed'] == SEED
    assert hashlib.sha256(BASELINE.read_bytes()).hexdigest() == meta['published_all_games_sha256']
    with gzip.open(BASELINE, 'rt') as stream:
        baseline = json.load(stream)['Dragonstorm']

    trace = {}
    for arm in ('old', 'trial'):
        assert meta['trace_engine_exits'][arm] == 0
        path, trace[arm] = single_job('trace', arm, baseline)
        assert '[fd] T2 pre=1 FALLBACK lookahead' in trace[arm]
    headers = {}
    for arm in ('old', 'trial'):
        headers[arm] = [int(m.group(1)) for m in re.finditer(
            r'^\[trace\] T2 top-level depth=5 sub_depth=(\d+) main1',
            trace[arm], flags=re.MULTILINE)]
    assert headers['old'] == [0, 1, 2, 3, 4]
    assert headers['trial'] == [0, 1, 2, 3]
    old_tail = trace['old'].split('[trace] T2 top-level depth=5 sub_depth=4 main1', 1)[1]
    assert 'win=7  all=[land:Unclaimed Territory;]' in old_tail
    assert '-> T2 COMMITTED sub_depth=4: <pass>  win=7' in old_tail
    trial_tail = trace['trial'].split('[trace] T2 top-level depth=5 sub_depth=3 main1', 1)[1]
    assert '-> T2 COMMITTED sub_depth=3: spells[Rite of Flame,Ruby Medallion]  win=9' in trial_tail
    assert 'val=200  win=9' in trial_tail

    census_rows = {}
    for arm in ('old', 'trial'):
        assert meta['census_engine_exits'][arm] == 0
        path, data = single_job('census', arm, baseline)
        with (path / 'turn.tsv').open() as stream:
            rows = list(csv.DictReader((line for line in stream if not line.startswith('#')),
                                       delimiter='\t'))
        t2 = {(r['root'], r['pre']): r for r in rows if r['turn'] == '2'}
        assert set(t2) == {('2', '1'), ('1', '1')}
        assert all(r['contended'] == '0' and r['probe'] == '0' for r in t2.values())
        assert t2[('2', '1')]['units'] == '1832'
        assert t2[('2', '1')]['budget'] == t2[('1', '1')]['budget'] == '18000'
        census_rows[arm] = int(t2[('1', '1')]['units'])
    assert census_rows == {'old': 24594, 'trial': 6843}

    path = HERE / 'grid'
    gridmeta = json.loads((path / 'meta.json').read_text())
    assert gridmeta['engine_exit'] == 0 and gridmeta['binary_sha256'] == meta['binary_sha256']
    manifest = json.loads((path / 'manifest.json').read_text())
    files = raw(path / 'wins.tar.gz')
    assert len(manifest['jobs']) == 12 and len(files) == 24
    stderr(path)
    got = {}
    for job in manifest['jobs']:
        assert job['seed'] == job['game_index'] == SEED and job['games'] == 1
        arm = job['name'].split('__', 1)[0]
        budget = job['budget_ms']
        assert job['name'].endswith(f'_b{budget}')
        assert (arm, budget) not in got
        got[(arm, budget)] = game_row(files, job)
        assert f'{job["name"]}: played=1 ' in (path / 'batch.out').read_text()
    for budget, (old_turn, trial_turn) in EXPECTED_GRID.items():
        assert got[('old', budget)][0] == old_turn
        assert got[('trial', budget)][0] == trial_turn
    for arm in ('old', 'trial'):
        published = baseline[arm][str(SEED)]
        assert got[(arm, 20)] == (published['wt'], published['digest'], published['units'])
    assert got[('old', 24)][1] == got[('trial', 24)][1] == baseline['old'][str(SEED)]['digest']
    print('PASS: exact trace/census controls and 12 budget-grid games match archive')


if __name__ == '__main__':
    main()
