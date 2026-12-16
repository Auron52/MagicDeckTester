#!/usr/bin/env python3
"""Reconcile bounded-reserve focused rows with the published fresh block."""

import gzip
import json
import tarfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
PUBLISHED = HERE.parent / 'full-alpha-bloom-1541000-complete' / 'all-games.json.gz'


def read(tar, name):
    return tar.extractfile(tar.getmember(name)).read().decode()


def rows(tar, directory):
    manifest = json.loads(read(tar, directory + '/manifest.json'))
    assert manifest['same_seed_inflight'] == 0
    found = {}
    for job in manifest['jobs']:
        assert job['games'] == 1 and job['seed'] == job['game_index']
        name = directory + '/wins/' + job['name']
        seed, turn, digest = read(tar, name + '.wins').strip().split()
        unit_seed, units = read(tar, name + '.units').strip().split()
        assert seed == unit_seed and int(seed) == job['seed']
        deck = job['name'].removeprefix('trial__').rsplit('_alpha_bloom_c', 1)[0]
        assert (deck, int(seed)) not in found
        found[(deck, int(seed))] = {'wt': int(turn), 'digest': digest, 'units': int(units)}
    return found


def main():
    meta = json.loads((HERE / 'meta.json').read_text())
    assert meta['source_commit'] == '1fcf549f5'
    assert meta['source_tree'] == 'f8203baa8804986aed57c2f0bae607beb7b9733d'
    assert meta['focused_pct'] == meta['fd_on_pct'] == '10'
    assert meta['fd_off_pct'] == '0'
    prior = json.load(gzip.open(PUBLISHED, 'rt'))
    with tarfile.open(HERE / 'runs.tar.gz', 'r:gz') as tar:
        focused = rows(tar, 'bp-wave-balanced-focused')
        on = rows(tar, 'bp-wave-balanced-fd-control')
        off = rows(tar, 'bp-wave-balanced-fd-control-off')
        assert len(focused) == 10
        assert set(on) == set(off) == {('BloodSun', 1541895)}
        for (deck, seed), actual in focused.items():
            old = prior[deck]['old'][str(seed)]
            if (deck, seed) == ('Hydras', 1541284):
                assert prior[deck]['trial'][str(seed)]['wt'] == 7
            else:
                assert old['wt'] == prior[deck]['trial'][str(seed)]['wt']
            assert (actual['wt'], actual['digest']) == (old['wt'], old['digest'])
        assert (off['BloodSun', 1541895]['wt'], off['BloodSun', 1541895]['digest']) == (4, '9c30b170b1df16c8')
        assert (on['BloodSun', 1541895]['wt'], on['BloodSun', 1541895]['digest']) == (5, '7f0c201d0f880f69')
        for directory in ('bp-wave-balanced-fd-control', 'bp-wave-balanced-fd-control-off'):
            assert '[fd-diverge]' not in read(tar, directory + '/batch.err')
            assert '=== BATCH done (1 jobs, 1 games) ===' in read(tar, directory + '/batch.out')
        trace = read(tar, 'bp-wave-balanced-fd-control/trace.err')
        cuts = [line for line in trace.splitlines() if line.startswith('[bp-wave-reserve]')]
        assert len(cuts) == 2 and all('remaining=0' in line for line in cuts)
        assert 'scanned=27/31 known=4' in cuts[0]
        assert 'scanned=153/169 known=16' in cuts[1]
    print('verified: ten focused game rows, paired Blood Sun off/on, and two zero-budget cuts')


if __name__ == '__main__':
    main()
