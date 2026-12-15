#!/usr/bin/env python3
"""Check Dragonstorm walk ablation on every changed held-out seed."""

import gzip
import json
import tarfile
from pathlib import Path


HERE = Path(__file__).resolve().parent
PARENT = HERE.parent
PUBLISHED = {
    1525305: PARENT / 'full-b24-1525000-complete/all-games.json.gz',
    1525413: PARENT / 'full-b24-1525000-complete/all-games.json.gz',
    1534607: PARENT / 'full-shipped-1534000-complete/all-games.json.gz',
    1534904: PARENT / 'full-shipped-1534000-complete/all-games.json.gz',
}


def raw(path):
    with tarfile.open(path, 'r:gz') as stream:
        return {item.name: stream.extractfile(item).read().decode()
                for item in stream.getmembers() if item.isfile()}


def published(seed, arm):
    with gzip.open(PUBLISHED[seed], 'rt') as stream:
        return json.load(stream)['Dragonstorm'][arm][str(seed)]


def check_job(path, job, expected, seed):
    assert job['deck'] == 'decks/Dragonstorm/Dragonstorm.cod'
    assert job['profile'] == 'decks/Dragonstorm/Dragonstorm.profile.json'
    assert job['seed'] == job['game_index'] == seed and job['games'] == 1
    assert job.get('budget_ms', 20) == 20
    name = job['name']
    files = raw(path / 'wins.tar.gz')
    assert {'wins/' + name + '.wins', 'wins/' + name + '.units'} <= set(files)
    useed, turn, digest = files['wins/' + name + '.wins'].split()
    vseed, units = files['wins/' + name + '.units'].split()
    assert useed == vseed == str(seed)
    assert (int(turn), digest, int(units)) == (expected['wt'], expected['digest'], expected['units'])
    assert f'{name}: played=1 ' in (path / 'batch.out').read_text()
    assert '[fd-diverge]' not in gzip.open(path / 'batch.err.gz', 'rt').read()


def main():
    meta = json.loads((HERE / 'meta.json').read_text())
    assert meta['source_commit'] == '0b90c0aa9a53759331a3e8353aace18bfd28284d'
    assert meta['source_tree'] == '0e82402f06dee8624ee9f525165a79dd462f3615'
    assert meta['binary_sha256'] == '2200ea14c2d10568b8df51dde80e4c818e4c9c8879c95a06ed79ebb536d41d09'
    results = json.loads((HERE / 'deficits/meta.json').read_text())
    assert results['source_commit'] == meta['source_commit']
    assert results['binary_sha256'] == meta['binary_sha256']
    for group, seeds in (('deficits', (1525305, 1525413)), ('benefit', (1534607,))):
        for label in ('old', 'a_default', 'a_walk_off'):
            path = HERE / group / label
            manifest = json.loads((path / 'manifest.json').read_text())
            assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == len(seeds)
            assert {job['seed'] for job in manifest['jobs']} == set(seeds)
            expected_files = {'wins/' + job['name'] + suffix
                              for job in manifest['jobs'] for suffix in ('.wins', '.units')}
            assert set(raw(path / 'wins.tar.gz')) == expected_files
            for job in manifest['jobs']:
                seed = job['seed']
                assert job['name'] == label + '__Dragonstorm_' + str(seed)
                arm = 'trial' if label.startswith('a_') else 'old'
                assert job['flags']['MTG_MANA_SOLVER_PLAY'] is False
                assert job['flags'].get('MTG_MANA_SOLVER_AUGMENT', False) == (arm == 'trial')
                expected = published(seed, 'trial' if label == 'a_default' else 'old')
                check_job(path, job, expected, seed)
            if group == 'deficits':
                result = results['controls'][label]
                assert result['exit'] == 0 and result['fd_count'] == 0
                assert result['flags'].get('MTG_AUGMENT_WALK_EXTRA') == ('0' if label == 'a_walk_off' else None)
                for seed in seeds:
                    expected = published(seed, 'trial' if label == 'a_default' else 'old')
                    assert result['rows'][str(seed)] == {
                        'win_turn': expected['wt'], 'digest': expected['digest'], 'units': expected['units']}
    # The fourth seed is already archived with more detailed pass and payment controls.
    sibling = PARENT / 'dragonstorm1534904-walk-extra-ablation-complete/ablation'
    for label in ('old_default', 'a_default', 'a_walk_off'):
        path = sibling / label
        manifest = json.loads((path / 'manifest.json').read_text())
        assert len(manifest['jobs']) == 1
        job = manifest['jobs'][0]
        expected = published(1534904, 'trial' if label == 'a_default' else 'old')
        check_job(path, job, expected, 1534904)
    print('PASS: all four changed Dragonstorm seeds match published and off-arm raw rows')


if __name__ == '__main__':
    main()
