#!/usr/bin/env python3
"""Reconcile a read-only sidecar population arm against every published game row.

sidecar/off arms compare with published prior A; the original arm compares with published original."""

import argparse
import gzip
import hashlib
import json
import re
from collections import Counter, defaultdict
from pathlib import Path

MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
PUBLISHED = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard/full-alpha-bloom-1541000-complete'
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
FIRST = 1541000
ROW = re.compile(r'^([^:]+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')
PREFIX = 'trial__'
FD = re.compile(r'^\[fd-diverge\] seed=(\d+) job=(\S+)')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def score(turn):
    return turn if turn > 0 else 9


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('arm', choices=('off', 'sidecar', 'original'))
    parser.add_argument('--stem', default='pure-sidecar')
    args = parser.parse_args()
    out = SCRATCH / f'{args.stem}-published-{args.arm}'
    meta = json.loads((out / 'meta.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    assert sha256(out / 'manifest.json') == meta['manifest_sha256']
    assert sha256(PUBLISHED / 'all-games.json.gz') == meta['published_all_games_sha256']
    jobs = json.loads((out / 'manifest.json').read_text())['jobs']
    global PREFIX
    PREFIX = 'old__' if args.arm == 'original' else 'trial__'
    ref = 'old' if args.arm == 'original' else 'trial'
    assert len(jobs) == 6900
    output = (out / 'batch.out').read_text()
    assert '=== BATCH done (6900 jobs, 69000 games) ===' in output
    printed = {}
    for line in output.splitlines():
        match = ROW.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in printed
            printed[name] = {'games': int(games), 'units': int(units), 'cpu_ms': int(cpu)}
    assert set(printed) == {job['name'] for job in jobs}
    rows = defaultdict(dict)
    cost = defaultdict(lambda: {'units': 0, 'cpu_ms': 0})
    for job in jobs:
        name = job['name']
        assert name.startswith(PREFIX)
        deck, chunk_text = name.removeprefix(PREFIX).rsplit('_alpha_bloom_c', 1)
        chunk = int(chunk_text)
        assert 0 <= chunk < 100 and job['seed'] == job['game_index'] == FIRST + 10 * chunk
        assert printed[name]['games'] == job['games'] == 10
        wins = (out / 'wins' / (name + '.wins')).read_text().splitlines()
        units = (out / 'wins' / (name + '.units')).read_text().splitlines()
        assert len(wins) == len(units) == 10
        total = 0
        for offset, (win, unit) in enumerate(zip(wins, units)):
            seed_text, turn_text, digest = win.split()
            unit_seed, count_text = unit.split()
            seed = int(seed_text)
            assert seed == FIRST + 10 * chunk + offset and unit_seed == seed_text
            assert seed not in rows[deck]
            count = int(count_text)
            rows[deck][seed] = {'wt': int(turn_text), 'digest': digest, 'units': count}
            total += count
        assert total == printed[name]['units']
        cost[deck]['units'] += total
        cost[deck]['cpu_ms'] += printed[name]['cpu_ms']
    assert len(rows) == 69
    seeds = set(range(FIRST, FIRST + 1000))
    assert all(set(group) == seeds for group in rows.values())
    prior = json.load(gzip.open(PUBLISHED / 'all-games.json.gz', 'rt'))
    assert set(rows) == set(prior)
    changed_vs_prior_a = []
    outcome_changed_vs_prior_a = []
    new_later_vs_prior_a = []
    deck_summary = {}
    for deck, data in sorted(rows.items()):
        delta = earlier = later = 0
        for seed, new in data.items():
            old = prior[deck]['old'][str(seed)]
            prior_a = prior[deck][ref][str(seed)]
            shift = score(new['wt']) - score(old['wt'])
            delta += shift
            earlier += shift < 0
            later += shift > 0
            if new != prior_a:
                item = {'deck': deck, 'seed': seed, 'old': old,
                        'prior_a': prior_a, 'new_a': new}
                changed_vs_prior_a.append(item)
                if (new['wt'], new['digest']) != (prior_a['wt'], prior_a['digest']):
                    outcome_changed_vs_prior_a.append(item)
                if score(new['wt']) > score(prior_a['wt']):
                    new_later_vs_prior_a.append(item)
        deck_summary[deck] = {'net_turns': delta, 'earlier': earlier,
                              'later': later, 'a_cost': cost[deck]}
    fd = set()
    for line in (out / 'batch.err').read_text().splitlines():
        match = FD.match(line)
        if match:
            seed, name = match.groups()
            assert name.startswith(PREFIX)
            deck = name.removeprefix(PREFIX).rsplit('_alpha_bloom_c', 1)[0]
            assert deck in rows and int(seed) in seeds
            fd.add((deck, int(seed)))
    prior_result = json.loads((PUBLISHED / 'result.json').read_text())
    prior_old_fd = {tuple(x) for x in prior_result['fd']['old']}
    classification = Counter('better' if x['net_turns'] < 0 else
                             'worse' if x['net_turns'] > 0 else 'tie'
                             for x in deck_summary.values())
    result = {'status': 'COMPLETE', 'source_commit': meta['source_commit'],
              'source_tree': meta['source_tree'], 'binary_sha256': meta['binary_sha256'],
              'manifest_sha256': meta['manifest_sha256'], 'decks': 69,
              'games_per_deck': 1000, 'classification': dict(classification),
              'deck_summary': deck_summary, 'changed_vs_prior_a': changed_vs_prior_a,
              'outcome_changed_vs_prior_a': outcome_changed_vs_prior_a,
              'new_later_vs_prior_a': new_later_vs_prior_a,
              'fd_trial': sorted([list(x) for x in fd]),
              'fd_only_trial': sorted([list(x) for x in fd - prior_old_fd]),
              'a_cost_totals': {key: sum(v[key] for v in cost.values())
                                for key in ('units', 'cpu_ms')}}
    (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    with gzip.open(out / 'all-games.json.gz', 'wt') as stream:
        json.dump(rows, stream, sort_keys=True)
    table = [f'# Same-seed 1541000: read-only sidecar probe, {args.arm} arm', '',
             '| Deck | A minus published original summed turns | A earlier | A later |',
             '|---|---:|---:|---:|']
    for deck, data in deck_summary.items():
        table.append(f"| {deck} | {data['net_turns']:+d} | {data['earlier']} | {data['later']} |")
    (out / 'main69-table.md').write_text('\n'.join(table) + '\n')
    print(json.dumps({'classification': result['classification'],
                      'changed_vs_prior_a': len(changed_vs_prior_a),
                      'outcome_changed_vs_prior_a': outcome_changed_vs_prior_a,
                      'new_later_vs_prior_a': len(new_later_vs_prior_a),
                      'worse_decks': {d: v for d, v in deck_summary.items() if v['net_turns'] > 0},
                      'fd_only_trial': result['fd_only_trial'],
                      'a_cost_totals': result['a_cost_totals']}, indent=2))


if __name__ == '__main__':
    main()
