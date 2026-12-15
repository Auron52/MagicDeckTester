#!/usr/bin/env python3
"""Independently reconcile Dragonstorm flag-ablation manifests and raw game rows."""

import gzip
import json
import re
import tarfile
from pathlib import Path


HERE = Path(__file__).resolve().parent
OPTIONAL = (
    'MTG_MANA_PLAN_CERT', 'MTG_MANA_IDEAL_ORDER', 'MTG_MANA_NATIVE_TAIL',
    'MTG_AUGMENT_NONBINDING_BOUND', 'MTG_AUGMENT_NO_PLAN_PRICE',
    'MTG_AUGMENT_LAZY_CAND_RESET',
)
PASS = re.compile(r'^\[la-pass\] T2 d(\d+) COMMIT used=(\d+) delta=(\d+) win=(\d+) value=(\d+)$')
SKIP = re.compile(r'^\[la-pass\] T2 d(\d+) .* SKIP$')
OLD = (7, '65e7f85dfebdb38d', 46753, [40, 360, 1621, 4336, 18237], [])
A = (-1, '9c02c8132daa2c40', 36908, [40, 360, 1642, 4801], [4])


def raw(path):
    with tarfile.open(path, 'r:gz') as stream:
        return {item.name: stream.extractfile(item).read().decode()
                for item in stream.getmembers() if item.isfile()}


def main():
    meta = json.loads((HERE / 'meta.json').read_text())
    assert meta['source_commit'] == 'f53f6daa99f2168a7123ee795a4ec7ad5976ad19'
    assert meta['binary_sha256'] == '59e248bb6f30415fc0569312605cf9b73a9a4c7db553ba8648a4642cb14ba8e4'
    summary = json.loads((HERE / 'results.json').read_text())
    labels = {'old', 'a_all', 'augment_only', 'augment_off'}
    labels.update('without_' + flag.lower().replace('mtg_', '') for flag in OPTIONAL)
    assert set(summary) == labels
    for label in sorted(labels):
        path = HERE / label
        result = summary[label]
        assert result['exit'] == 0 and result['fd_count'] == 0
        manifest = json.loads((path / 'manifest.json').read_text())
        assert manifest['same_seed_inflight'] == 0 and len(manifest['jobs']) == 1
        job = manifest['jobs'][0]
        assert job['name'] == label + '__Dragonstorm_1534904'
        assert job['seed'] == job['game_index'] == 1534904
        assert job['games'] == 1 and 'budget_ms' not in job
        assert job['profile'] == 'decks/Dragonstorm/Dragonstorm.profile.json'
        assert job['flags'] == result['flags']
        if label == 'old':
            assert not job['flags'].get('MTG_MANA_SOLVER_AUGMENT', False)
        elif label == 'augment_off':
            assert job['flags']['MTG_MANA_SOLVER_AUGMENT'] is False
            assert all(job['flags'][flag] for flag in OPTIONAL)
        else:
            assert job['flags']['MTG_MANA_SOLVER_AUGMENT'] is True
            off = [flag for flag in OPTIONAL if not job['flags'][flag]]
            if label == 'augment_only':
                assert off == list(OPTIONAL)
            elif label == 'a_all':
                assert not off
            else:
                assert off == [next(flag for flag in OPTIONAL
                                    if label == 'without_' + flag.lower().replace('mtg_', ''))]
        files = raw(path / 'wins.tar.gz')
        assert set(files) == {'wins/' + job['name'] + '.wins', 'wins/' + job['name'] + '.units'}
        seed, turn, digest = files['wins/' + job['name'] + '.wins'].split()
        useed, units = files['wins/' + job['name'] + '.units'].split()
        assert seed == useed == '1534904'
        stderr = gzip.open(path / 'batch.err.gz', 'rt').read()
        assert '[fd-diverge]' not in stderr
        trace = [line for line in stderr.splitlines() if line.startswith('[la-pass]')]
        assert trace[0] == '[la-pass] T2 d0 before=0 remaining=18000 ENTER'
        costs = [int(match.group(3)) for line in trace if (match := PASS.fullmatch(line))]
        skips = [int(match.group(1)) for line in trace if (match := SKIP.fullmatch(line))]
        assert (int(turn), digest, int(units), costs, skips) == (
            result['win_turn'], result['digest'], result['units'], result['pass_costs'], result['skips'])
        assert f'{job["name"]}: played=1 ' in (path / 'batch.out').read_text()
        expected = OLD if label in ('old', 'augment_off') else A
        if label in ('augment_only', 'without_mana_native_tail'):
            expected = (A[0], A[1], 37448, A[3], A[4])
        assert (int(turn), digest, int(units), costs, skips) == expected
    print('PASS: ten raw game rows, flag masks, pass costs and depth-4 gates match archive')


if __name__ == '__main__':
    main()
