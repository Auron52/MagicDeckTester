#!/usr/bin/env python3
"""Recheck raw Dragonstorm walk-ablation rows, costs and payment statistics."""

import gzip
import json
import re
import tarfile
from pathlib import Path


HERE = Path(__file__).resolve().parent
PASS = re.compile(r'^\[la-pass\] T2 d(\d+) COMMIT used=(\d+) delta=(\d+) win=(\d+) value=(\d+)$')
CAND = re.compile(r'^\[la-cand\] d(\d+) ci=(\d+) before=(\d+) delta=(\d+) plan=(.*)$')
OLD = (7, '65e7f85dfebdb38d', 46753)
A = (-1, '9c02c8132daa2c40', 36908)
OLD_PASSES = [40, 360, 1621, 4336, 18237]
A_PASSES = [40, 360, 1642, 4801]
OLD_CAND = {2: [1, 561, 628, 431], 3: [1, 1448, 1522, 1365]}
A_CAND = {2: [1, 568, 635, 438], 3: [1, 1590, 1673, 1537]}


def raw(path):
    with tarfile.open(path, 'r:gz') as stream:
        return {item.name: stream.extractfile(item).read().decode()
                for item in stream.getmembers() if item.isfile()}


def check_control(path, expected, name):
    manifest = json.loads((path / 'manifest.json').read_text())
    assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == 1
    job = manifest['jobs'][0]
    assert job['name'] == name and job['seed'] == job['game_index'] == 1534904
    assert job['games'] == 1 and job['profile'] == 'decks/Dragonstorm/Dragonstorm.profile.json'
    files = raw(path / 'wins.tar.gz')
    assert set(files) == {'wins/' + name + '.wins', 'wins/' + name + '.units'}
    seed, turn, digest = files['wins/' + name + '.wins'].split()
    useed, units = files['wins/' + name + '.units'].split()
    assert seed == useed == '1534904'
    assert (int(turn), digest, int(units)) == expected
    assert f'{name}: played=1 ' in (path / 'batch.out').read_text()
    stderr = gzip.open(path / 'batch.err.gz', 'rt').read()
    assert '[fd-diverge]' not in stderr
    stats = [line for line in stderr.splitlines() if line.startswith('[mana-play]')]
    assert len(stats) == 1 and 'seed=1534904' in stats[0]
    return job, stderr, stats[0]


def main():
    stats_meta = json.loads((HERE / 'stats/meta.json').read_text())
    assert stats_meta['source_commit'] == '841e0598ede9f53f24f028e84809760cf2af31a5'
    assert stats_meta['binary_sha256'] == 'bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4'
    for label, expected in (('old', OLD), ('trial', A)):
        job, stderr, line = check_control(HERE / 'stats' / label, expected,
                                          label + '__Dragonstorm_1534904_stats')
        assert not [text for text in stderr.splitlines() if text.startswith('[la-')]
        assert job['flags']['MTG_MANA_SOLVER_PLAY'] is False
        assert 'MTG_MANA_SOLVER_PLAY_STATS' in stats_meta['flags']
        if label == 'old':
            assert 'lever=0 ' in line and 'gate=0/0/0/0/' in line
        else:
            assert 'lever=2 ' in line
        if label == 'trial':
            assert 'gate=6406/0/6406/' in line and 'consider=0/0/0/' in line

    meta = json.loads((HERE / 'ablation/meta.json').read_text())
    assert meta['source_commit'] == '0b90c0aa9a53759331a3e8353aace18bfd28284d'
    assert meta['source_tree'] == '0e82402f06dee8624ee9f525165a79dd462f3615'
    assert meta['binary_sha256'] == '2200ea14c2d10568b8df51dde80e4c818e4c9c8879c95a06ed79ebb536d41d09'
    assert set(meta['controls']) == {'old_default', 'old_walk_off', 'a_default', 'a_walk_on', 'a_walk_off'}
    for label, result in meta['controls'].items():
        expected = A if label in ('a_default', 'a_walk_on') else OLD
        job, stderr, line = check_control(HERE / 'ablation' / label, expected,
                                          label + '__Dragonstorm_1534904')
        assert result['exit'] == 0 and result['fd_count'] == 0
        assert (result['win_turn'], result['digest'], result['units']) == expected
        assert job['flags'] == (json.loads((HERE / 'stats' / ('old' if label.startswith('old') else 'trial')
                                            / 'manifest.json').read_text())['jobs'][0]['flags'])
        flag = result['flags'].get('MTG_AUGMENT_WALK_EXTRA')
        assert flag == ('0' if label.endswith('_off') else '1' if label == 'a_walk_on' else None)
        lines = stderr.splitlines()
        passes = [int(match.group(3)) for text in lines if (match := PASS.fullmatch(text))]
        expected_passes = A_PASSES if expected == A else OLD_PASSES
        assert passes == expected_passes
        candidates = [match for text in lines if (match := CAND.fullmatch(text))]
        assert len(candidates) == 8
        expected_cand = A_CAND if expected == A else OLD_CAND
        for depth in (2, 3):
            rows = [match for match in candidates if int(match.group(1)) == depth]
            assert [int(row.group(2)) for row in rows] == [0, 1, 2, 3]
            costs = [int(row.group(4)) for row in rows]
            assert costs == expected_cand[depth] and sum(costs) == passes[depth]
        if label.startswith('old'):
            assert 'lever=0 ' in line and 'gate=0/0/0/0/' in line
        else:
            assert 'lever=2 ' in line and 'consider=0/0/0/' in line
            if label == 'a_walk_off':
                assert 'gate=7231/0/7231/' in line
            else:
                assert 'gate=6406/0/6406/' in line
    print('PASS: seven exact rows, five pass/candidate traces and all A gate refusals reconcile')


if __name__ == '__main__':
    main()
