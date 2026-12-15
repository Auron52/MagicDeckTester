#!/usr/bin/env python3
"""Reconcile Dragonstorm fallback candidate costs against raw game streams."""

import gzip
import json
import re
import tarfile
from pathlib import Path


HERE = Path(__file__).resolve().parent
PASS = re.compile(r'^\[la-pass\] T2 d(\d+) COMMIT used=(\d+) delta=(\d+) win=(\d+) value=(\d+)$')
CAND = re.compile(r'^\[la-cand\] d(\d+) ci=(\d+) before=(\d+) delta=(\d+) plan=(.*)$')
EXPECTED = {
    'old': (7, '65e7f85dfebdb38d', 46753, [40, 360, 1621, 4336, 18237]),
    'trial': (-1, '9c02c8132daa2c40', 36908, [40, 360, 1642, 4801]),
    'trial_off': (-1, '9c02c8132daa2c40', 36908, [40, 360, 1642, 4801]),
}
EXPECTED_CANDIDATES = {
    'old': {2: [1, 561, 628, 431], 3: [1, 1448, 1522, 1365]},
    'trial': {2: [1, 568, 635, 438], 3: [1, 1590, 1673, 1537]},
}


def raw(path):
    with tarfile.open(path, 'r:gz') as stream:
        return {item.name: stream.extractfile(item).read().decode()
                for item in stream.getmembers() if item.isfile()}


def main():
    meta = json.loads((HERE / 'meta.json').read_text())
    assert meta['source_commit'] == 'c7e3d3e2b5a1e55e0d5c6b5d24d986764106d9cd'
    assert meta['source_tree'] == 'e00093bda1335fb7066fb1dc949e95d7c220fa9d'
    assert meta['binary_sha256'] == '5e225b72a18c035cd5477a88d2a3b771250a74c2ab2c1fade0106da823a5d2f3'
    assert set(meta['controls']) == set(EXPECTED)
    for label, expected in EXPECTED.items():
        path = HERE / label
        result = meta['controls'][label]
        assert result['exit'] == 0 and result['fd_count'] == 0
        manifest = json.loads((path / 'manifest.json').read_text())
        assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == 1
        job = manifest['jobs'][0]
        assert job['name'] == label + '__Dragonstorm_1534904'
        assert job['seed'] == job['game_index'] == 1534904 and job['games'] == 1
        assert job['profile'] == 'decks/Dragonstorm/Dragonstorm.profile.json'
        files = raw(path / 'wins.tar.gz')
        assert set(files) == {'wins/' + job['name'] + '.wins', 'wins/' + job['name'] + '.units'}
        seed, turn, digest = files['wins/' + job['name'] + '.wins'].split()
        useed, units = files['wins/' + job['name'] + '.units'].split()
        assert seed == useed == '1534904'
        stderr = gzip.open(path / 'batch.err.gz', 'rt').read()
        assert '[fd-diverge]' not in stderr
        lines = stderr.splitlines()
        assert '[la-pass] T2 d0 before=0 remaining=18000 ENTER' in lines
        passes = [int(match.group(3)) for line in lines if (match := PASS.fullmatch(line))]
        candidates = [match for line in lines if (match := CAND.fullmatch(line))]
        assert (int(turn), digest, int(units), passes) == expected
        assert (result['win_turn'], result['digest'], result['units']) == expected[:3]
        assert result['passes'] == [[depth, cost] for depth, cost in enumerate(passes)]
        assert f'{job["name"]}: played=1 ' in (path / 'batch.out').read_text()
        if label == 'trial_off':
            assert not candidates and result['candidate_count'] == 0
            assert 'MTG_LA_CAND_TRACE' not in result['flags']
        else:
            assert len(candidates) == result['candidate_count'] == 8
            assert result['flags']['MTG_LA_CAND_TRACE'] == '1534904'
            for depth in (2, 3):
                rows = [match for match in candidates if int(match.group(1)) == depth]
                assert [int(row.group(2)) for row in rows] == [0, 1, 2, 3]
                costs = [int(row.group(4)) for row in rows]
                assert costs == EXPECTED_CANDIDATES[label][depth]
                assert sum(costs) == passes[depth] == result['candidate_units'][str(depth)]
                assert rows[0].group(5) == 'spells[Rite of Flame,Ruby Medallion]'
                assert all(row.group(5) == '<pass>' for row in rows[1:])
                assert all(int(rows[i + 1].group(3)) == int(rows[i].group(3)) + costs[i]
                           for i in range(3))
    old = EXPECTED_CANDIDATES['old']
    trial = EXPECTED_CANDIDATES['trial']
    assert [trial[2][i] - old[2][i] for i in range(4)] == [0, 7, 7, 7]
    assert [trial[3][i] - old[3][i] for i in range(4)] == [0, 142, 151, 172]
    assert 21 + 142 + 151 + 172 == 486
    print('PASS: three exact game rows and all 486 extra candidate units reconcile')


if __name__ == '__main__':
    main()
