#!/usr/bin/env python3
"""Verify the bounded positive reserve screen from archived raw game rows."""

import gzip
import hashlib
import json
import re
import tarfile
from collections import Counter, defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
PUBLISHED = HERE.parent / 'full-alpha-bloom-1541000-complete'
FIRST = 1541000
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
    assert meta['source_commit'].startswith('adeeac97f')
    assert meta['source_tree'] == result['source_tree'] == 'b686d64021ee8da4d445dd80f13f443af61205f5'
    assert meta['binary_sha256'] == result['binary_sha256'] == 'a5ba43df9ef3408f6053de5c8b1895878fe6fb142b58a9439361f6aabfd39c62'
    assert sha256(manifest_bytes) == meta['manifest_sha256'] == result['manifest_sha256']
    assert len(jobs) == 6900 and sum(job['games'] for job in jobs) == 69000
    assert result['status'] == 'COMPLETE' and result['decks'] == 69
    assert meta['binary_kind'] == 'Release -O3'
    assert meta['flags']['MTG_BP_WAVE_RESERVE_PCT'] == '10'
    assert meta['flags']['MTG_AUGMENT_WALK_CUT'] == '0'
    assert sha256((PUBLISHED / 'manifest.json').read_bytes()) == meta['published_manifest_sha256']
    assert sha256((PUBLISHED / 'all-games.json.gz').read_bytes()) == meta['published_all_games_sha256']
    batch = (HERE / 'batch.out').read_text()
    assert '=== BATCH done (6900 jobs, 69000 games) ===' in batch
    printed = {}
    for line in batch.splitlines():
        match = ROW.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in printed
            printed[name] = (int(games), int(units), int(cpu))
    job_by_name = {job['name']: job for job in jobs}
    assert set(printed) == set(job_by_name)
    archived = json.load(gzip.open(HERE / 'all-games.json.gz', 'rt'))
    prior = json.load(gzip.open(PUBLISHED / 'all-games.json.gz', 'rt'))
    assert set(archived) == set(prior) and len(archived) == 69
    cost = defaultdict(lambda: {'units': 0, 'cpu_ms': 0})
    pending = {}
    processed = set()
    seen_files = set()
    with tarfile.open(HERE / 'wins.tar.gz', 'r|gz') as files:
        for member in files:
            if member.isdir():
                continue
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
            deck, chunk_text = name.removeprefix('trial__').rsplit('_alpha_bloom_c', 1)
            chunk = int(chunk_text)
            assert 0 <= chunk < 100
            assert job['seed'] == job['game_index'] == FIRST + 10 * chunk
            assert job['games'] == printed[name][0] == 10
            wins, units = item['wins'].decode().splitlines(), item['units'].decode().splitlines()
            assert len(wins) == len(units) == 10
            count_sum = 0
            for offset, (win, unit) in enumerate(zip(wins, units)):
                seed, turn, digest = win.split()
                unit_seed, count = unit.split()
                assert seed == unit_seed and int(seed) == FIRST + 10 * chunk + offset
                row = {'wt': int(turn), 'digest': digest, 'units': int(count)}
                assert archived[deck][seed] == row
                count_sum += row['units']
            assert count_sum == printed[name][1]
            cost[deck]['units'] += count_sum
            cost[deck]['cpu_ms'] += printed[name][2]
            processed.add(name)
            del pending[name]
    assert len(seen_files) == 13800 and not pending
    assert processed == set(job_by_name)
    expected = {str(seed) for seed in range(FIRST, FIRST + 1000)}
    changed = []
    new_later = []
    classification = Counter()
    for deck, rows in sorted(archived.items()):
        assert set(rows) == expected
        delta = earlier = later = 0
        for seed in sorted(expected, key=int):
            new = rows[seed]
            old = prior[deck]['old'][seed]
            prior_a = prior[deck]['trial'][seed]
            difference = score(new['wt']) - score(old['wt'])
            delta += difference
            earlier += difference < 0
            later += difference > 0
            if new != prior_a:
                item = {'deck': deck, 'seed': int(seed), 'old': old,
                        'prior_a': prior_a, 'new_a': new}
                changed.append(item)
                if score(new['wt']) > score(prior_a['wt']):
                    new_later.append(item)
        assert result['deck_summary'][deck] == {
            'net_turns': delta, 'earlier': earlier, 'later': later,
            'a_cost': cost[deck]}
        classification['better' if delta < 0 else 'worse' if delta > 0 else 'tie'] += 1
    key = lambda row: (row['deck'], row['seed'])
    assert sorted(changed, key=key) == sorted(result['changed_vs_prior_a'], key=key)
    assert sorted(new_later, key=key) == sorted(result['new_later_vs_prior_a'], key=key)
    assert dict(classification) == result['classification']
    assert {key: sum(v[key] for v in cost.values()) for key in ('units', 'cpu_ms')} == result['a_cost_totals']
    fd = set()
    for line in gzip.open(HERE / 'batch.err.gz', 'rt'):
        match = FD.match(line)
        if match:
            seed, name = match.groups()
            deck = name.removeprefix('trial__').rsplit('_alpha_bloom_c', 1)[0]
            assert deck in archived and seed in expected
            fd.add((deck, int(seed)))
    prior_result = json.loads((PUBLISHED / 'result.json').read_text())
    old_fd = {tuple(x) for x in prior_result['fd']['old']}
    assert sorted([list(x) for x in fd]) == result['fd_trial']
    assert sorted([list(x) for x in fd - old_fd]) == result['fd_only_trial']
    with tarfile.open(HERE / 'controls.tar.gz', 'r:gz') as controls:
        def control_text(name):
            return controls.extractfile(controls.getmember(name)).read().decode()

        for prefix, arm, expected_jobs in (
            ('bp-wave-balanced-positive-focused', 'trial', 11),
            ('bp-wave-balanced-positive-original-control', 'old', 4),
        ):
            control_jobs = json.loads(control_text(prefix + '/manifest.json'))['jobs']
            assert len(control_jobs) == expected_jobs
            assert f'=== BATCH done ({expected_jobs} jobs, {expected_jobs} games) ===' in control_text(prefix + '/batch.out')
            control_fd = [line for line in control_text(prefix + '/batch.err').splitlines()
                          if line.startswith('[fd-diverge]')]
            if arm == 'trial':
                assert not control_fd
            else:
                assert len(control_fd) == 1 and 'seed=1541453 job=old__EldraziDisplacerFlicker_' in control_fd[0]
            for job in control_jobs:
                assert job['games'] == 1 and job['seed'] == job['game_index']
                deck = job['name'].split('__', 1)[1].rsplit('_alpha_bloom_c', 1)[0]
                name = prefix + '/wins/' + job['name']
                seed, turn, digest = control_text(name + '.wins').strip().split()
                unit_seed, units = control_text(name + '.units').strip().split()
                assert seed == unit_seed and int(seed) == job['seed']
                prior_old = prior[deck]['old'][seed]
                assert (int(turn), digest) == (prior_old['wt'], prior_old['digest'])
                if arm == 'old':
                    assert int(units) == prior_old['units']
                elif (deck, int(seed)) == ('Hydras', 1541284):
                    assert prior[deck]['trial'][seed]['wt'] == 7
                else:
                    assert (int(turn), digest) == (prior[deck]['trial'][seed]['wt'],
                                                   prior[deck]['trial'][seed]['digest'])
    print('verified: 6,900 jobs, 69,000 raw rows, deck sums, changes, costs, FD and 15 focused controls')


if __name__ == '__main__':
    main()
