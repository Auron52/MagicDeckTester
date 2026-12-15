#!/usr/bin/env python3
"""Recheck Dragonstorm Apex-gate screen and prior gate-verification controls."""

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
APEX = {
    1525305: (4, '1db78f009f54950c', 29954),
    1525413: (4, 'e6dd84a21e861709', 15026),
    1534607: (4, 'bc76ef707fec47fc', 6802),
    1534904: (7, '65e7f85dfebdb38d', 46871),
}


def raw(path):
    with tarfile.open(path, 'r:gz') as stream:
        return {item.name: stream.extractfile(item).read().decode()
                for item in stream.getmembers() if item.isfile()}


def published(seed, arm):
    with gzip.open(PUBLISHED[seed], 'rt') as stream:
        row = json.load(stream)['Dragonstorm'][arm][str(seed)]
    return row['wt'], row['digest'], row['units']


def game(path, job):
    files = raw(path / 'wins.tar.gz')
    name = job['name']
    seed, turn, digest = files['wins/' + name + '.wins'].split()
    useed, units = files['wins/' + name + '.units'].split()
    assert seed == useed == str(job['seed'])
    assert f'{name}: played=1 ' in (path / 'batch.out').read_text()
    stderr = gzip.open(path / 'batch.err.gz', 'rt').read()
    assert '[fd-diverge]' not in stderr
    return (int(turn), digest, int(units)), stderr


def main():
    verify_meta = json.loads((HERE / 'verify_mode/meta.json').read_text())
    assert verify_meta['source_commit'] == 'f1cff500a244c5199ddd3bdd872a54b6a95dc407'
    assert verify_meta['binary_sha256'] == 'f28327ccfc4030c407c6a3c7e775dc364ed6e174dffb329200fc91667d92af77'
    for label, expected, violations in (
        ('old_verify', APEX[1534607], 804),
        ('a_gate_kept_verify', APEX[1534607], 804),
        ('a_default_verify', published(1534607, 'trial'), 0),
    ):
        path = HERE / 'verify_mode' / label
        manifest = json.loads((path / 'manifest.json').read_text())
        assert len(manifest['jobs']) == 1
        job = manifest['jobs'][0]
        assert job['seed'] == 1534607 and job['games'] == 1
        row, stderr = game(path, job)
        assert row == expected
        assert f'VIOLATIONS={violations}' in stderr
        if violations:
            assert '[sel-gate-exact] refused=5792 VIOLATIONS=804' in stderr
            assert '[sel-gate-exact] VIOLATION t4 [Ruby Medallion,Apex of Power,Utvara Hellkite,]' in stderr

    meta = json.loads((HERE / 'controls/meta.json').read_text())
    assert meta['source_commit'] == '79781f7d26e23225c845f3729208a4f258a41cf2'
    assert meta['source_tree'] == 'a6f717760dfb929bacabc22ca161fe0b5f713f26'
    assert meta['binary_sha256'] == 'ca6a5163f6e1261655c6a19d76f107604d3d077d7002c4da4910c1a84e544bad'
    assert set(meta['controls']) == {'old_default', 'old_apex', 'a_default', 'a_gate_kept', 'a_gate_apex'}
    for label, result in meta['controls'].items():
        assert result['exit'] == 0 and result['fd_count'] == 0
        flags = result['flags']
        assert flags['MTG_BP_DEV_SEQ_ALL'] == flags['MTG_DVS_DEFER_DEPTH_GUARD'] == '1'
        assert flags['MTG_MANA_SOLVER_PLAY_STATS'] == '1'
        assert flags.get('MTG_SEL_GATE_APEX_FLOAT_EXEMPT') == ('1' if 'apex' in label else None)
        assert flags.get('MTG_AUGMENT_WIDEN_SUSPEND_GATE') == ('0' if label in ('a_gate_kept', 'a_gate_apex') else None)
        path = HERE / 'controls' / label
        manifest = json.loads((path / 'manifest.json').read_text())
        assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == 4
        assert {job['seed'] for job in manifest['jobs']} == set(PUBLISHED)
        for job in manifest['jobs']:
            seed = job['seed']
            assert job['name'] == label + '__Dragonstorm_' + str(seed)
            assert job['deck'] == 'decks/Dragonstorm/Dragonstorm.cod'
            assert job['profile'] == 'decks/Dragonstorm/Dragonstorm.profile.json'
            assert job['game_index'] == seed and job['games'] == 1 and job.get('budget_ms', 20) == 20
            assert job['flags']['MTG_MANA_SOLVER_PLAY'] is False
            assert job['flags'].get('MTG_MANA_SOLVER_AUGMENT', False) == label.startswith('a_')
            expected = (APEX[seed] if 'apex' in label else
                        published(seed, 'trial' if label == 'a_default' else 'old'))
            row, stderr = game(path, job)
            assert row == expected
            assert result['rows'][str(seed)] == {'win_turn': row[0], 'digest': row[1], 'units': row[2]}
        stats = [line for line in gzip.open(path / 'batch.err.gz', 'rt') if line.startswith('[mana-play]')]
        assert len(stats) == 4
        for line in stats:
            fields = dict(field.split('=', 1) for field in line.split()[1:] if '=' in field)
            asks, pays, refuses = map(int, fields['gate'].split('/')[:3])
            assert pays == 0 and refuses == asks
            assert int(fields['lever']) == (2 if label.startswith('a_') else 0)
    print('PASS: 20 exact game rows and three gate-verification controls reconcile')


if __name__ == '__main__':
    main()
