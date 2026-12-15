#!/usr/bin/env python3
"""Recheck all four Dragonstorm exact-gate ablation arms from raw rows."""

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


def main():
    meta = json.loads((HERE / 'meta.json').read_text())
    assert meta['source_commit'] == 'f1cff500a244c5199ddd3bdd872a54b6a95dc407'
    assert meta['source_tree'] == '543be4c494e372b66a52d8c6b5f6d7d7406610f2'
    assert meta['binary_sha256'] == 'f28327ccfc4030c407c6a3c7e775dc364ed6e174dffb329200fc91667d92af77'
    assert set(meta['controls']) == {'a_default', 'a_gate_on', 'a_gate_kept', 'a_walk_off'}
    for label, result in meta['controls'].items():
        assert result['exit'] == 0 and result['fd_count'] == 0
        flags = result['flags']
        assert flags['MTG_BP_DEV_SEQ_ALL'] == flags['MTG_DVS_DEFER_DEPTH_GUARD'] == '1'
        assert flags['MTG_MANA_SOLVER_PLAY_STATS'] == '1'
        assert flags.get('MTG_AUGMENT_WIDEN_SUSPEND_GATE') == (
            '1' if label == 'a_gate_on' else '0' if label == 'a_gate_kept' else None)
        assert flags.get('MTG_AUGMENT_WALK_EXTRA') == ('0' if label == 'a_walk_off' else None)
        path = HERE / label
        manifest = json.loads((path / 'manifest.json').read_text())
        assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == 4
        assert {job['seed'] for job in manifest['jobs']} == set(PUBLISHED)
        files = raw(path / 'wins.tar.gz')
        assert len(files) == 8
        stderr = gzip.open(path / 'batch.err.gz', 'rt').read()
        assert '[fd-diverge]' not in stderr
        stat_rows = {}
        for line in stderr.splitlines():
            if not line.startswith('[mana-play]'): continue
            fields = dict(field.split('=', 1) for field in line.split()[1:] if '=' in field)
            seed, lever, turn = (int(fields[key]) for key in ('seed', 'lever', 'wt'))
            asks, pays, refuses = map(int, fields['gate'].split('/')[:3])
            assert seed in PUBLISHED and seed not in stat_rows
            assert lever == 2 and asks > 0 and pays == 0 and refuses == asks
            assert 'consider=0/0/0/' in line
            stat_rows[seed] = turn
        assert set(stat_rows) == set(PUBLISHED)
        for job in manifest['jobs']:
            seed = job['seed']
            assert job['name'] == label + '__Dragonstorm_' + str(seed)
            assert job['deck'] == 'decks/Dragonstorm/Dragonstorm.cod'
            assert job['profile'] == 'decks/Dragonstorm/Dragonstorm.profile.json'
            assert job['games'] == 1 and job['game_index'] == seed and job.get('budget_ms', 20) == 20
            assert job['flags']['MTG_MANA_SOLVER_PLAY'] is False
            assert job['flags']['MTG_MANA_SOLVER_AUGMENT'] is True
            expected = published(seed, 'trial' if label in ('a_default', 'a_gate_on') else 'old')
            name = job['name']
            useed, turn, digest = files['wins/' + name + '.wins'].split()
            v_seed, units = files['wins/' + name + '.units'].split()
            assert useed == v_seed == str(seed)
            assert (int(turn), digest, int(units)) == (expected['wt'], expected['digest'], expected['units'])
            assert result['rows'][str(seed)] == {
                'win_turn': expected['wt'], 'digest': expected['digest'], 'units': expected['units']}
            assert stat_rows[seed] == expected['wt']
            assert f'{name}: played=1 ' in (path / 'batch.out').read_text()
    print('PASS: 16 exact game rows, four flag masks and zero A pay admits reconcile')


if __name__ == '__main__':
    main()
