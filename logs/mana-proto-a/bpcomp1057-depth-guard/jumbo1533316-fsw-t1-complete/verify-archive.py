#!/usr/bin/env python3
"""Check exact Jumbo rows and the turn-1 search diagnosis."""

import gzip
import json
import tarfile
from pathlib import Path


HERE = Path(__file__).resolve().parent
BASELINE = HERE.parent / 'full-shipped-1533000-complete/all-games.json.gz'
SEED = 1533316


def raw(path):
    with tarfile.open(path, 'r:gz') as stream:
        return {item.name: stream.extractfile(item).read().decode()
                for item in stream.getmembers() if item.isfile()}


def main():
    meta = json.loads((HERE / 'meta.json').read_text())
    assert meta['seed'] == SEED
    with gzip.open(BASELINE, 'rt') as stream:
        baseline = json.load(stream)['JumboCactuar']
    rows = {}
    for arm in ('old', 'trial'):
        assert meta['controls'][arm]['engine_exit'] == 0
        path = HERE / arm
        manifest = json.loads((path / 'manifest.json').read_text())
        assert len(manifest['jobs']) == 1
        job = manifest['jobs'][0]
        assert job['seed'] == job['game_index'] == SEED and job['games'] == 1
        assert job['name'].startswith(arm + '__JumboCactuar_')
        files = raw(path / 'wins.tar.gz')
        assert len(files) == 2
        seed, turn, digest = files['wins/' + job['name'] + '.wins'].split()
        useed, units = files['wins/' + job['name'] + '.units'].split()
        assert seed == useed == str(SEED)
        expected = baseline[arm][str(SEED)]
        assert (int(turn), digest, int(units)) == (expected['wt'], expected['digest'], expected['units'])
        stdout = (path / 'batch.out').read_text()
        assert f'{job["name"]}: played=1 ' in stdout
        stderr = gzip.open(path / 'batch.err.gz', 'rt').read()
        assert '[fd-diverge]' not in stderr
        rows[arm] = [line for line in stderr.splitlines() if line.startswith('[fsw]')]
    assert any('T1 d4 ' in line and 'p=land=Forest;Utopia Sprawl@10' in line
               and 'tail=4 ' in line for line in rows['old'])
    assert any('T1 d4 ' in line and 'p=land=Forest;Utopia Sprawl@10' in line
               and 'tail=9 ' in line for line in rows['trial'])
    assert any('T1 d1 ' in line and 'p=land=Forest;Utopia Sprawl@10' in line
               and 'tail=6 ' in line for line in rows['trial'])
    assert any('T1 d1 ' in line and 'p=land=Forest; fresh=0' in line
               and 'tail=5 ' in line for line in rows['trial'])
    print('PASS: both published rows and the turn-1 search trace are archived')


if __name__ == '__main__':
    main()
