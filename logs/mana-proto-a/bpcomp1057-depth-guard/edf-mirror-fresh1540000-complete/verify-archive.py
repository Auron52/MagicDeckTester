#!/usr/bin/env python3
"""Independently recheck the archived EDF play and depth-8 raw rows."""

import gzip
import json
import tarfile
from pathlib import Path


HERE = Path(__file__).resolve().parent


def members(path):
    with tarfile.open(path, 'r:gz') as stream:
        return {entry.name: stream.extractfile(entry).read().decode()
                for entry in stream.getmembers() if entry.isfile()}


def main():
    result = json.loads((HERE / 'result.json').read_text())
    manifest = json.loads((HERE / 'manifest.json').read_text())
    raw = members(HERE / 'wins.tar.gz')
    assert len(manifest['jobs']) == 300 and len(raw) == 600
    checked = 0
    for job in manifest['jobs']:
        name = job['name']
        arm = name.split('__', 1)[0]
        wins = raw['wins/' + name + '.wins'].splitlines()
        units = raw['wins/' + name + '.units'].splitlines()
        assert len(wins) == len(units) == job['games'] == 10
        for offset, (wline, uline) in enumerate(zip(wins, units)):
            seed, wt, digest = wline.split()
            useed, unit = uline.split()
            assert seed == useed and int(seed) == job['seed'] + offset
            assert result['rows'][arm][seed] == {
                'wt': int(wt), 'digest': digest, 'units': int(unit)}
            checked += 1
    assert checked == 3000
    d8meta = json.loads((HERE / 'd8/meta.json').read_text())
    d8manifest = json.loads((HERE / 'd8/manifest.json').read_text())
    d8raw = members(HERE / 'd8/wins.tar.gz')
    assert d8meta['engine_exit'] == 0 and d8meta['fd_lines'] == 0
    assert len(d8manifest['jobs']) == 6 and len(d8raw) == 12
    for job in d8manifest['jobs']:
        name = job['name']
        seed, wt, digest = d8raw['wins/' + name + '.wins'].split()
        useed, unit = d8raw['wins/' + name + '.units'].split()
        assert seed == useed == str(job['seed'])
        assert d8meta['rows'][name] == {
            'wt': int(wt), 'digest': digest, 'units': int(unit)}
    assert '[fd-diverge]' not in gzip.open(HERE / 'd8/batch.err.gz', 'rt').read()
    print('PASS: 3,000 play rows and six depth-8 rows match archived raw files')


if __name__ == '__main__':
    main()
