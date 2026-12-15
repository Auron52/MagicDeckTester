#!/usr/bin/env python3
"""Check exact Dragonstorm rows and identical turn-2 FSW print streams."""

import gzip
import json
import tarfile
from pathlib import Path


HERE = Path(__file__).resolve().parent
BASELINE = HERE.parent / 'full-shipped-1534000-complete/all-games.json.gz'
SEED = 1534904


def raw(path):
    with tarfile.open(path, 'r:gz') as stream:
        return {item.name: stream.extractfile(item).read().decode()
                for item in stream.getmembers() if item.isfile()}


def main():
    meta = json.loads((HERE / 'meta.json').read_text())
    assert meta['seed'] == SEED
    with gzip.open(BASELINE, 'rt') as stream:
        baseline = json.load(stream)['Dragonstorm']
    traces = {}
    for arm in ('old', 'trial'):
        assert meta['controls'][arm]['engine_exit'] == 0
        path = HERE / arm
        manifest = json.loads((path / 'manifest.json').read_text())
        assert len(manifest['jobs']) == 1
        job = manifest['jobs'][0]
        assert job['seed'] == job['game_index'] == SEED and job['games'] == 1
        assert job['name'].startswith(arm + '__Dragonstorm_')
        files = raw(path / 'wins.tar.gz')
        assert len(files) == 2
        seed, turn, digest = files['wins/' + job['name'] + '.wins'].split()
        useed, units = files['wins/' + job['name'] + '.units'].split()
        assert seed == useed == str(SEED)
        expected = baseline[arm][str(SEED)]
        assert (int(turn), digest, int(units)) == (expected['wt'], expected['digest'], expected['units'])
        assert f'{job["name"]}: played=1 ' in (path / 'batch.out').read_text()
        stderr = gzip.open(path / 'batch.err.gz', 'rt').read()
        assert '[fd-diverge]' not in stderr
        traces[arm] = [line for line in stderr.splitlines() if line.startswith('[fsw]')]
    assert len(traces['old']) == len(traces['trial']) == 156
    assert traces['old'] == traces['trial']
    assert all(' T2 ' in line and ' tail=9 ' in line for line in traces['old'])
    assert any('p=land=Unclaimed Territory;' in line for line in traces['old'])
    assert any('p=land=Mountain;Rite of Flame,Ruby Medallion,' in line for line in traces['old'])
    print('PASS: both published rows and 156 identical turn-2 FSW rows are archived')


if __name__ == '__main__':
    main()
