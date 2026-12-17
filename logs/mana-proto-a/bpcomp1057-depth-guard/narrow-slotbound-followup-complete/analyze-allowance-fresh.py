#!/usr/bin/env python3
"""Reconcile an allowance A arm on fresh 1543000 against the archived paired block (original and slim-sidecar A)."""

import gzip
import json
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
BLOCK = HERE / 'fresh1543000_slim_sidecar/block'
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
FIRST = 1543000
ROW = re.compile(r'^([^:]+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')
FD = re.compile(r'^\[fd-diverge\] seed=(\d+) job=(\S+)')


def score(turn):
    return turn if turn > 0 else 9


def main(pct):
    out = SCRATCH / f'allowance-p{pct}-fresh1543000'
    meta = json.loads((out / 'meta.json').read_text())
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    batch = (out / 'batch.out').read_text()
    assert '=== BATCH done (6900 jobs, 69000 games) ===' in batch
    printed = {}
    for line in batch.splitlines():
        m = ROW.fullmatch(line)
        if m:
            printed[m.group(1)] = {'units': int(m.group(3)), 'cpu_ms': int(m.group(4))}
    ref = json.load(gzip.open(BLOCK / 'all-games.json.gz', 'rt'))
    rows = defaultdict(dict)
    cost = defaultdict(lambda: {'units': 0, 'cpu_ms': 0})
    for job in json.loads((out / 'manifest.json').read_text())['jobs']:
        name = job['name']
        deck = name.removeprefix('trial__').rsplit('_alpha_bloom_c', 1)[0]
        wins = (out / 'wins' / (name + '.wins')).read_text().splitlines()
        units = dict(line.split() for line in (out / 'wins' / (name + '.units')).read_text().splitlines())
        for line in wins:
            seed, turn, digest = line.split()
            rows[deck][seed] = {'wt': int(turn), 'digest': digest, 'units': int(units[seed])}
        cost[deck]['units'] += printed[name]['units']
        cost[deck]['cpu_ms'] += printed[name]['cpu_ms']
    assert set(rows) == set(ref) and all(len(v) == 1000 for v in rows.values())
    fd = set()
    for line in (out / 'batch.err').read_text().splitlines():
        m = FD.match(line)
        if m:
            fd.add((m.group(2).removeprefix('trial__').rsplit('_alpha_bloom_c', 1)[0], m.group(1)))
    old_fd = set()
    for line in gzip.open(BLOCK / 'batch.err.gz', 'rt'):
        m = FD.match(line)
        if m and m.group(2).startswith('old__'):
            old_fd.add((m.group(2).removeprefix('old__').rsplit('_alpha_bloom_c', 1)[0], m.group(1)))
    deck_summary, later, earlier, vs_prior = {}, [], [], []
    for deck in sorted(rows):
        net = e = l = 0
        for seed, r in rows[deck].items():
            o = ref[deck]['old'][seed]
            p = ref[deck]['trial'][seed]
            d = score(r['wt']) - score(o['wt'])
            net += d; e += d < 0; l += d > 0
            if d > 0:
                later.append({'deck': deck, 'seed': int(seed), 'orig': o['wt'], 'allow': r['wt'], 'slim_a': p['wt']})
            if d < 0:
                earlier.append({'deck': deck, 'seed': int(seed), 'orig': o['wt'], 'allow': r['wt'], 'slim_a': p['wt']})
            if r['wt'] != p['wt']:
                vs_prior.append({'deck': deck, 'seed': int(seed), 'orig': o['wt'], 'allow': r['wt'], 'slim_a': p['wt']})
        deck_summary[deck] = {'net_turns': net, 'earlier': e, 'later': l, 'cost': cost[deck]}
    cls = Counter('better' if v['net_turns'] < 0 else 'worse' if v['net_turns'] > 0 else 'tie' for v in deck_summary.values())
    result = {'pct': pct, 'source_tree': meta['source_tree'], 'binary_sha256': meta['binary_sha256'],
              'classification': dict(cls), 'earlier': len(earlier), 'later': later,
              'changed_vs_slim_a': vs_prior,
              'worse_decks': {d: v for d, v in deck_summary.items() if v['net_turns'] > 0},
              'fd_only_trial': sorted(map(list, fd - old_fd)),
              'units': sum(c['units'] for c in cost.values()), 'cpu_ms': sum(c['cpu_ms'] for c in cost.values()),
              'deck_summary': deck_summary}
    (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    with gzip.open(out / 'all-games.json.gz', 'wt') as s:
        json.dump(rows, s, sort_keys=True)
    show = {k: result[k] for k in ('classification', 'earlier', 'later', 'worse_decks', 'fd_only_trial', 'units', 'cpu_ms')}
    show['changed_vs_slim_a_n'] = len(vs_prior)
    show['nets'] = {d: v['net_turns'] for d, v in deck_summary.items() if v['net_turns']}
    print(json.dumps(show, indent=1))


if __name__ == '__main__':
    main(int(sys.argv[1]))
