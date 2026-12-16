#!/usr/bin/env python3
"""Verify the archived 69-deck bounded-reserve paired population from raw game rows."""

import gzip
import hashlib
import json
import re
import tarfile
from collections import Counter, defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
FIRST = 1542000
ROW = re.compile(r'^([^:]+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')
FD = re.compile(r'^\[fd-diverge\] seed=(\d+) job=(\S+)')


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def score(turn):
    return turn if turn > 0 else 9


def main():
    meta = json.loads((HERE / 'meta.json').read_text())
    result = json.loads((HERE / 'result.json').read_text())
    manifest_bytes = (HERE / 'manifest.json').read_bytes()
    jobs = json.loads(manifest_bytes)['jobs']
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    assert meta['source_tree'] == result['source_tree'] == 'b686d64021ee8da4d445dd80f13f443af61205f5'
    assert meta['binary_sha256'] == result['binary_sha256'] == 'ebc9fe9587c6d6acd8831b7d6ef89b28e7ba209dc5ccf5e9051ce4ed59f79a0d'
    assert sha256(manifest_bytes) == meta['manifest_sha256'] == result['manifest_sha256']
    assert len(jobs) == 13800 and sum(job['games'] for job in jobs) == 138000
    assert result['status'] == 'COMPLETE' and result['decks'] == 69
    assert meta['flags']['MTG_LA_START_ALPHA_PCT'] == '126'
    assert meta['flags']['MTG_DRAGONSTORM_T1_BLOOM_FRONT'] == '1'
    assert meta['flags']['MTG_BP_WAVE_RESERVE_PCT'] == '10'
    assert meta['flags']['MTG_AUGMENT_WALK_CUT'] == '0'
    assert meta['pgo_trained_on'] == 'suite'
    batch = (HERE / 'batch.out').read_text()
    assert '=== BATCH done (13800 jobs, 138000 games) ===' in batch
    printed = {}
    for line in batch.splitlines():
        match = ROW.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in printed
            printed[name] = (int(games), int(units), int(cpu))
    assert set(printed) == {job['name'] for job in jobs}
    archived = json.load(gzip.open(HERE / 'all-games.json.gz', 'rt'))
    assert len(archived) == 69
    cost = defaultdict(lambda: {'old': {'units': 0, 'cpu_ms': 0},
                                'trial': {'units': 0, 'cpu_ms': 0}})
    job_by_name = {job['name']: job for job in jobs}
    pending = {}
    processed = set()
    seen_files = set()
    # Stream once: random extraction from a gzip tar seeks and decompresses
    # from its beginning for each of 27,600 members.
    with tarfile.open(HERE / 'wins.tar.gz', 'r|gz') as files:
        for member in files:
            assert member.isfile()
            basename = Path(member.name).name
            assert basename not in seen_files
            seen_files.add(basename)
            name, extension = basename.rsplit('.', 1)
            assert name in job_by_name and extension in ('wins', 'units')
            item = pending.setdefault(name, {})
            assert extension not in item
            item[extension] = files.extractfile(member).read()
            if len(item) != 2:
                continue
            job = job_by_name[name]
            arm, rest = name.split('__', 1)
            deck, chunk_text = rest.rsplit('_alpha_bloom_c', 1)
            chunk = int(chunk_text)
            assert arm in ('old', 'trial') and 0 <= chunk < 100
            assert job['seed'] == job['game_index'] == FIRST + 10 * chunk
            assert job['games'] == printed[name][0] == 10
            win_bytes, unit_bytes = item['wins'], item['units']
            assert sha256(win_bytes) == result['job_checksums'][name]['wins']
            assert sha256(unit_bytes) == result['job_checksums'][name]['units']
            wins, units = win_bytes.decode().splitlines(), unit_bytes.decode().splitlines()
            assert len(wins) == len(units) == 10
            count_sum = 0
            for offset, (win, unit) in enumerate(zip(wins, units)):
                seed, turn, digest = win.split()
                unit_seed, count = unit.split()
                assert seed == unit_seed and int(seed) == FIRST + 10 * chunk + offset
                row = {'wt': int(turn), 'digest': digest, 'units': int(count)}
                assert archived[deck][arm][seed] == row
                count_sum += row['units']
            assert count_sum == printed[name][1]
            cost[deck][arm]['units'] += count_sum
            cost[deck][arm]['cpu_ms'] += printed[name][2]
            processed.add(name)
            del pending[name]
    assert len(seen_files) == 27600 and not pending
    assert processed == set(job_by_name)
    assert set(archived) == set(cost) == set(result['deck_summary'])
    expected = {str(seed) for seed in range(FIRST, FIRST + 1000)}
    changes = []
    classification = Counter()
    for deck, arms in sorted(archived.items()):
        assert set(arms['old']) == set(arms['trial']) == expected
        delta = earlier = later = 0
        for seed in sorted(expected, key=int):
            old, trial = arms['old'][seed], arms['trial'][seed]
            difference = score(trial['wt']) - score(old['wt'])
            delta += difference
            earlier += difference < 0
            later += difference > 0
            if difference:
                changes.append({'deck': deck, 'seed': int(seed),
                                'old_wt': old['wt'], 'trial_wt': trial['wt'],
                                'delta': difference, 'old_digest': old['digest'],
                                'trial_digest': trial['digest']})
        assert result['deck_summary'][deck] == {
            'net_turns': delta, 'earlier': earlier, 'later': later,
            'old_cost': cost[deck]['old'], 'trial_cost': cost[deck]['trial']}
        classification['better' if delta < 0 else 'worse' if delta > 0 else 'tie'] += 1
    assert changes == result['changes']
    assert dict(classification) == result['classification']
    assert sum(row['delta'] < 0 for row in changes) == result['earlier']
    assert sum(row['delta'] > 0 for row in changes) == result['later_or_lost']
    totals = {arm: {key: sum(cost[deck][arm][key] for deck in cost)
                    for key in ('units', 'cpu_ms')} for arm in ('old', 'trial')}
    assert totals == result['cost_totals']
    fd = {'old': set(), 'trial': set()}
    for line in gzip.open(HERE / 'batch.err.gz', 'rt'):
        match = FD.match(line)
        if match:
            seed, name = match.groups()
            arm, rest = name.split('__', 1)
            deck = rest.rsplit('_alpha_bloom_c', 1)[0]
            assert arm in fd and deck in archived and str(seed) in expected
            fd[arm].add((deck, int(seed)))
    assert result['fd'] == {arm: sorted([list(x) for x in fd[arm]]) for arm in fd}
    assert result['fd_only_trial'] == sorted([list(x) for x in fd['trial'] - fd['old']])
    print('verified: 13,800 jobs, 138,000 raw game rows, all deck sums, costs and FD records')


if __name__ == '__main__':
    main()
