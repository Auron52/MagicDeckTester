#!/usr/bin/env python3
"""Reconcile an extra paired held-out block (argv[1] = first seed) for the A-added allowance build."""

import gzip
import hashlib
import json
import re
from collections import Counter, defaultdict
from pathlib import Path

import sys
FIRST = int(sys.argv[1])
OUT = Path(f'/workspaces/MagicDeckTester/build/scratch/mana-proto-a/allowance-p50-block{FIRST}')
ROW = re.compile(r'^([^:]+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')
FD = re.compile(r'^\[fd-diverge\] seed=(\d+) job=(\S+)')


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def score(turn):
    return turn if turn > 0 else 9


def main():
    meta = json.loads((OUT / 'meta.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    assert meta['source_tree'] == 'b722b88fbcece24d3a56ba2c78bae40941075f0b'
    manifest_path = OUT / 'manifest.json'
    assert sha256(manifest_path) == meta['manifest_sha256']
    jobs = json.loads(manifest_path.read_text())['jobs']
    assert len(jobs) == 13800
    batch = (OUT / 'batch.out').read_text()
    assert '=== BATCH done (13800 jobs, 138000 games) ===' in batch
    printed = {}
    for line in batch.splitlines():
        match = ROW.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in printed
            printed[name] = {'games': int(games), 'units': int(units), 'cpu_ms': int(cpu)}
    assert set(printed) == {job['name'] for job in jobs}
    rows = defaultdict(lambda: {'old': {}, 'trial': {}})
    cost = defaultdict(lambda: {'old': {'units': 0, 'cpu_ms': 0},
                                'trial': {'units': 0, 'cpu_ms': 0}})
    job_checksums = {}
    for job in jobs:
        name = job['name']
        arm, rest = name.split('__', 1)
        deck, chunk_text = rest.rsplit('_alpha_bloom_c', 1)
        chunk = int(chunk_text)
        assert arm in ('old', 'trial') and 0 <= chunk < 100
        assert job['seed'] == job['game_index'] == FIRST + 10 * chunk
        assert printed[name]['games'] == job['games'] == 10
        wins_path = OUT / 'wins' / (name + '.wins')
        units_path = OUT / 'wins' / (name + '.units')
        wins = wins_path.read_text().splitlines()
        units = units_path.read_text().splitlines()
        assert len(wins) == len(units) == 10
        total_units = 0
        for offset, (win, unit) in enumerate(zip(wins, units)):
            seed_text, turn_text, digest = win.split()
            unit_seed, count_text = unit.split()
            seed = int(seed_text)
            assert seed == FIRST + 10 * chunk + offset and unit_seed == seed_text
            assert seed not in rows[deck][arm]
            count = int(count_text)
            rows[deck][arm][seed] = {'wt': int(turn_text), 'digest': digest, 'units': count}
            total_units += count
        assert total_units == printed[name]['units']
        cost[deck][arm]['units'] += total_units
        cost[deck][arm]['cpu_ms'] += printed[name]['cpu_ms']
        job_checksums[name] = {'wins': sha256(wins_path), 'units': sha256(units_path)}
    assert len(rows) == 69
    expected = set(range(FIRST, FIRST + 1000))
    assert all(set(arms['old']) == set(arms['trial']) == expected for arms in rows.values())
    fd = {'old': set(), 'trial': set()}
    for line in (OUT / 'batch.err').read_text().splitlines():
        match = FD.match(line)
        if match:
            seed, name = match.groups()
            arm, rest = name.split('__', 1)
            deck = rest.rsplit('_alpha_bloom_c', 1)[0]
            assert arm in fd and deck in rows and int(seed) in expected
            fd[arm].add((deck, int(seed)))
    changes = []
    deck_summary = {}
    for deck, arms in sorted(rows.items()):
        delta = 0
        earlier = later = 0
        for seed in sorted(expected):
            old, trial = arms['old'][seed], arms['trial'][seed]
            difference = score(trial['wt']) - score(old['wt'])
            delta += difference
            earlier += difference < 0
            later += difference > 0
            if difference:
                changes.append({'deck': deck, 'seed': seed, 'old_wt': old['wt'],
                                'trial_wt': trial['wt'], 'delta': difference,
                                'old_digest': old['digest'], 'trial_digest': trial['digest']})
        deck_summary[deck] = {'net_turns': delta, 'earlier': earlier, 'later': later,
                              'old_cost': cost[deck]['old'], 'trial_cost': cost[deck]['trial']}
    classification = Counter('better' if x['net_turns'] < 0 else 'worse' if x['net_turns'] > 0 else 'tie'
                             for x in deck_summary.values())
    totals = {arm: {key: sum(cost[deck][arm][key] for deck in cost)
                    for key in ('units', 'cpu_ms')} for arm in ('old', 'trial')}
    result = {'status': 'COMPLETE', 'source_commit': meta['source_commit'],
              'source_tree': meta['source_tree'], 'binary_sha256': meta['binary_sha256'],
              'manifest_sha256': meta['manifest_sha256'], 'decks': 69,
              'games_per_deck_arm': 1000, 'classification': dict(classification),
              'earlier': sum(x['delta'] < 0 for x in changes),
              'later_or_lost': sum(x['delta'] > 0 for x in changes),
              'changes': changes, 'deck_summary': deck_summary,
              'cost_totals': totals,
              'fd': {arm: sorted([list(x) for x in fd[arm]]) for arm in fd},
              'fd_only_trial': sorted([list(x) for x in fd['trial'] - fd['old']]),
              'job_checksums': job_checksums}
    with gzip.open(OUT / 'all-games.json.gz', 'wt') as stream:
        json.dump(rows, stream, sort_keys=True)
    (OUT / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    table = [f'# Held-out block {FIRST}: A-added allowance 50%', '',
             '| Deck | A minus original summed turns | A earlier | A later |',
             '|---|---:|---:|---:|']
    for deck, data in deck_summary.items():
        table.append(f"| {deck} | {data['net_turns']:+d} | {data['earlier']} | {data['later']} |")
    (OUT / 'main69-table.md').write_text('\n'.join(table) + '\n')
    print(json.dumps({'classification': result['classification'],
                      'earlier': result['earlier'], 'later_or_lost': result['later_or_lost'],
                      'worse_decks': {deck: row for deck, row in deck_summary.items() if row['net_turns'] > 0},
                      'fd_only_trial': result['fd_only_trial'], 'cost_totals': totals}, indent=2))


if __name__ == '__main__':
    main()
