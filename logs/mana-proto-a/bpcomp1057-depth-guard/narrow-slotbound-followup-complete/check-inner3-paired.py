#!/usr/bin/env python3
"""Reconcile the full-suite paired held-out blocks (run-inner3-paired-full.py): blocks 1550000 and 1551000, all 69
decks, old__ and trial__ arms of the inner-node pass in one batch. Prints per-block and pooled per-deck nets,
earlier/later games, A-only fd and same-batch units/CPU; pools them with the four-cohort inner3 screen
(inner3_p100_pooled/result.json) and the worse-deck re-measure (inner3_worse_heldout/result.json). Writes result.json + table.md into argv[1]
(default: the scratch output dir)."""

import gzip
import os
import hashlib
import json
import re
import sys
from collections import defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = Path(os.environ.get('CHECK_OUT', '/workspaces/MagicDeckTester/build/scratch/mana-proto-a/inner3-paired-full'))
DEST = Path(sys.argv[1]) if len(sys.argv) > 1 else OUT
ROW = re.compile(r'^([^:]+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')
FD = re.compile(r'^\[fd-diverge\] seed=(\d+) job=(\S+)')


def sha256(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def score(turn):
    return turn if turn > 0 else 9


def parse(name):
    block, arm, rest = name.split('__', 2)
    deck, chunk = rest.rsplit('_alpha_bloom_c', 1)
    return int(block[1:]), arm, deck, int(chunk)


def main():
    meta = json.loads((OUT / 'meta.json').read_text())
    BLOCKS, DECKS = tuple(meta['blocks']), tuple(meta['decks'])
    assert meta['status'] == 'ENGINE_COMPLETE' and meta['engine_exit'] == 0
    assert meta['source_tree'] == 'ff1271701dd24d82a491174de9bcefbc3b576552'
    assert sha256(OUT / 'manifest.json') == meta['manifest_sha256']
    jobs = json.loads((OUT / 'manifest.json').read_text())['jobs']
    njobs = len(BLOCKS) * 2 * 100 * len(DECKS)
    assert len(jobs) == njobs
    batch = (OUT / 'batch.out').read_text()
    assert f'=== BATCH done ({njobs} jobs, {njobs * 10} games) ===' in batch
    printed = {}
    for line in batch.splitlines():
        m = ROW.fullmatch(line)
        if m:
            printed[m.group(1)] = {'games': int(m.group(2)), 'units': int(m.group(3)), 'cpu_ms': int(m.group(4))}
    assert set(printed) == {j['name'] for j in jobs}
    rows = defaultdict(dict)                       # (block, deck, arm) -> seed -> row
    cost = defaultdict(lambda: {'units': 0, 'cpu_ms': 0})   # (deck, arm)
    raw = {}
    for job in jobs:
        name = job['name']
        block, arm, deck, chunk = parse(name)
        assert block in BLOCKS and arm in ('old', 'trial') and deck in DECKS
        assert job['seed'] == job['game_index'] == block + 10 * chunk
        wins_path, units_path = OUT / 'wins' / (name + '.wins'), OUT / 'wins' / (name + '.units')
        wins, units = wins_path.read_text().splitlines(), units_path.read_text().splitlines()
        assert len(wins) == len(units) == 10
        total = 0
        for offset, (w, u) in enumerate(zip(wins, units)):
            seed, turn, digest = w.split()
            useed, count = u.split()
            assert int(seed) == block + 10 * chunk + offset and useed == seed
            rows[(block, deck, arm)][int(seed)] = {'wt': int(turn), 'digest': digest, 'units': int(count)}
            total += int(count)
        assert total == printed[name]['units']
        cost[(deck, arm)]['units'] += total
        cost[(deck, arm)]['cpu_ms'] += printed[name]['cpu_ms']
        raw[name] = {'wins': sha256(wins_path), 'units': sha256(units_path)}
    fd = {'old': set(), 'trial': set()}
    for line in (OUT / 'batch.err').read_text().splitlines():
        m = FD.match(line)
        if m:
            block, arm, deck, _ = parse(m.group(2))
            fd[arm].add((deck, int(m.group(1))))
    per = defaultdict(dict)
    changes = []
    for deck in DECKS:
        for block in BLOCKS:
            old, trial = rows[(block, deck, 'old')], rows[(block, deck, 'trial')]
            assert set(old) == set(trial) == set(range(block, block + 1000))
            net = 0
            for seed in sorted(old):
                d = score(trial[seed]['wt']) - score(old[seed]['wt'])
                net += d
                if d:
                    changes.append({'deck': deck, 'block': block, 'seed': seed, 'old_wt': old[seed]['wt'],
                                    'trial_wt': trial[seed]['wt'], 'delta': d})
            per[deck][str(block)] = net
    pooled4 = dict(json.loads((HERE / 'inner3_p100_pooled/result.json').read_text())['pooled'])
    worse = json.loads((HERE / 'inner3_worse_heldout/result.json').read_text())['summary']
    for deck, row in worse.items():
        pooled4[deck] += row['new4']
    table = ['| Deck | ' + ' | '.join(str(b) for b in BLOCKS) + ' | New | Earlier | Later | Prior (inner3 4 cohorts + worse re-measure) | Pooled |'
             ' Units old->A | CPU old->A |', '|---|' + '---:|' * (len(BLOCKS) + 7)]
    summary = {}
    for deck in DECKS:
        new = sum(per[deck].values())
        earlier = sum(1 for c in changes if c['deck'] == deck and c['delta'] < 0)
        later = sum(1 for c in changes if c['deck'] == deck and c['delta'] > 0)
        p4 = pooled4[deck] if isinstance(pooled4[deck], int) else pooled4[deck].get('net', pooled4[deck])
        o, t = cost[(deck, 'old')], cost[(deck, 'trial')]
        upct = 100 * (t['units'] - o['units']) / o['units']
        cpct = 100 * (t['cpu_ms'] - o['cpu_ms']) / o['cpu_ms']
        summary[deck] = {'per_block': per[deck], 'new': new, 'earlier': earlier, 'later': later, 'prior': p4,
                         'pooled': new + p4, 'units_pct': round(upct, 2), 'cpu_pct': round(cpct, 2),
                         'old_cost': o, 'trial_cost': t}
        table.append(f'| {deck} | ' + ' | '.join(f'{per[deck][str(b)]:+d}' for b in BLOCKS) +
                     f' | {new:+d} | {earlier} | {later} | {p4:+d} | {new + p4:+d} | {upct:+.1f}% | {cpct:+.1f}% |')
    tot = {arm: {k: sum(cost[(d, arm)][k] for d in DECKS) for k in ('units', 'cpu_ms')} for arm in ('old', 'trial')}
    fd_only = sorted(fd['trial'] - fd['old'])
    lines = ['# Full-suite paired held-out blocks (inner3, p100): ' + ', '.join(map(str, BLOCKS)) + ', both arms one batch', '',
             *table, '',
             f'Total units old {tot["old"]["units"]} A {tot["trial"]["units"]} '
             f'({100 * (tot["trial"]["units"] - tot["old"]["units"]) / tot["old"]["units"]:+.2f}%); '
             f'CPU ms old {tot["old"]["cpu_ms"]} A {tot["trial"]["cpu_ms"]} '
             f'({100 * (tot["trial"]["cpu_ms"] - tot["old"]["cpu_ms"]) / tot["old"]["cpu_ms"]:+.2f}%)',
             'Pooled classification: ' + str({k: sum(1 for x in summary.values() if (x['pooled'] > 0) == (k == 'worse') and (x['pooled'] < 0) == (k == 'better')) for k in ('better', 'tie', 'worse')})
             + '; pooled worse: ' + str({d: x['pooled'] for d, x in summary.items() if x['pooled'] > 0}),
             'New-block classification: ' + str({k: sum(1 for x in summary.values() if (x['new'] > 0) == (k == 'worse') and (x['new'] < 0) == (k == 'better')) for k in ('better', 'tie', 'worse')})
             + '; new-block worse: ' + str({d: x['new'] for d, x in summary.items() if x['new'] > 0}),
             f'A-only fd: {fd_only}',
             'Later: ' + ', '.join(f'{c["deck"]} {c["seed"]} T{c["old_wt"]}->T{c["trial_wt"]}'
                                   for c in changes if c['delta'] > 0)]
    DEST.mkdir(parents=True, exist_ok=True)
    (DEST / 'table.md').write_text('\n'.join(lines) + '\n')
    result = {'status': 'COMPLETE', 'source_tree': meta['source_tree'], 'binary_sha256': meta['binary_sha256'],
              'manifest_sha256': meta['manifest_sha256'], 'summary': summary, 'changes': changes,
              'cost_totals': tot, 'fd': {a: sorted(map(list, fd[a])) for a in fd}, 'fd_only_trial': fd_only}
    (DEST / 'result.json').write_text(json.dumps(result, indent=1, sort_keys=True) + '\n')
    games = {f'{b}': {d: {a: rows[(b, d, a)] for a in ('old', 'trial')} for d in DECKS} for b in BLOCKS}
    with gzip.open(DEST / 'all-games.json.gz', 'wt') as z:
        json.dump(games, z, sort_keys=True)
    (DEST / 'raw_sha256.json').write_text(json.dumps(raw, sort_keys=True) + '\n')
    print('\n'.join(lines))


if __name__ == '__main__':
    main()
