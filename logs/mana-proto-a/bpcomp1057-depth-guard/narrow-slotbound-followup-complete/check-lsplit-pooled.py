#!/usr/bin/env python3
"""Reconcile the split-lists allowance candidate (d22ef42c3, p100) pooled over four held-out cohorts against each
cohort's original arm (and the m2 p50 allowance arm): per-deck nets, pooled nets, A-only fd, units."""

import gzip
import json
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
SCRATCH = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a')
OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else SCRATCH / 'lsplit-p100-pooled'
FD = re.compile(r'^\[fd-diverge\] seed=(\d+) job=(\S+)')
ROW = re.compile(r'^([^:]+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')


def load(path):
    return json.load(gzip.open(path, 'rt'))


def score(turn):
    return turn if turn > 0 else 9


def references():
    """cohort -> (old rows, m2 rows, old fd set, reference-A rows or None)."""
    pub = load(HERE.parent / 'full-alpha-bloom-1541000-complete/all-games.json.gz')
    pub_fd = json.loads((HERE.parent / 'full-alpha-bloom-1541000-complete/result.json').read_text())['fd']['old']
    m2 = load(HERE / 'published_allowance_p50/all-games.json.gz')
    yield '1541000', {d: pub[d]['old'] for d in pub}, m2, pub_fd, {d: pub[d]['trial'] for d in pub}
    ref = load(HERE / 'fresh1543000_slim_sidecar/block/all-games.json.gz')
    ref_fd = json.loads((HERE / 'fresh1543000_slim_sidecar/block/result.json').read_text())['fd']['old']
    m2 = load(HERE / 'fresh1543000_allowance_p50/all-games.json.gz')
    yield '1543000', {d: ref[d]['old'] for d in ref}, m2, ref_fd, {d: ref[d]['trial'] for d in ref}
    for first in ('1544000', '1545000'):
        base = HERE / f'block{first}_allowance_p50'
        rows = load(base / 'all-games.json.gz')
        fd = json.loads((base / 'result.json').read_text())['fd']['old']
        yield first, {d: rows[d]['old'] for d in rows}, {d: rows[d]['trial'] for d in rows}, fd, None


def main():
    meta = json.loads((OUT / 'meta.json').read_text())
    assert meta.get('status') == 'ENGINE_COMPLETE' and meta.get('engine_exit') == 0, meta.get('status')
    batch = (OUT / 'batch.out').read_text()
    assert '=== BATCH done (27600 jobs, 276000 games) ===' in batch
    cpu = defaultdict(int)
    for line in batch.splitlines():
        m = ROW.fullmatch(line)
        if m:
            cpu[m.group(1).split('__', 1)[0][1:]] += int(m.group(4))
    trial = defaultdict(lambda: defaultdict(dict))
    for wins in sorted((OUT / 'wins').glob('k*__trial__*.wins')):
        name = wins.name[:-5]
        cohort, _, rest = name.split('__', 2)
        deck = rest.rsplit('_alpha_bloom_c', 1)[0]
        units = dict(l.split() for l in (OUT / 'wins' / (name + '.units')).read_text().splitlines())
        for line in wins.read_text().splitlines():
            seed, wt, digest = line.split()
            trial[cohort[1:]][deck][seed] = {'wt': int(wt), 'digest': digest, 'units': int(units[seed])}
    fd = set()
    for line in (OUT / 'batch.err').read_text().splitlines():
        m = FD.match(line)
        if m:
            seed, name = m.groups()
            cohort, _, rest = name.split('__', 2)
            fd.add((cohort[1:], rest.rsplit('_alpha_bloom_c', 1)[0], int(seed)))
    net = defaultdict(dict)
    net_m2 = defaultdict(dict)
    later, earlier, fd_only, gains_lost, units = [], [], [], [], {}
    for cohort, old, m2, old_fd, ref_a in references():
        new = trial[cohort]
        assert set(new) == set(old) and len(new) == 69, cohort
        old_fd = {(d, int(s)) for d, s in old_fd}
        fd_only += [(c, d, s) for c, d, s in fd if c == cohort and (d, s) not in old_fd]
        u_old = u_new = 0
        for deck in sorted(new):
            assert set(new[deck]) == set(old[deck]) == set(m2[deck]) and len(new[deck]) == 1000, (cohort, deck)
            total = total_m2 = 0
            for seed in sorted(new[deck]):
                o, n, a = old[deck][seed], new[deck][seed], m2[deck][seed]
                shift = score(n['wt']) - score(o['wt'])
                total += shift
                total_m2 += score(a['wt']) - score(o['wt'])
                u_old += o['units']
                u_new += n['units']
                if shift > 0:
                    later.append((cohort, deck, int(seed), o['wt'], n['wt']))
                elif shift < 0:
                    earlier.append((cohort, deck, int(seed), o['wt'], n['wt']))
                if ref_a is not None and score(ref_a[deck][seed]['wt']) < score(o['wt']) and shift >= 0:
                    gains_lost.append((cohort, deck, int(seed), o['wt'], ref_a[deck][seed]['wt'], n['wt']))
            net[deck][cohort] = total
            net_m2[deck][cohort] = total_m2
        units[cohort] = {'old': u_old, 'lsplit': u_new, 'pct': round(100.0 * (u_new - u_old) / u_old, 3)}
    names = sorted({c for d in net.values() for c in d})
    pooled = {d: sum(net[d].values()) for d in net}
    pooled_m2 = {d: sum(net_m2[d].values()) for d in net_m2}
    cls = Counter('better' if v < 0 else 'worse' if v > 0 else 'tie' for v in pooled.values())
    lines = [f'# Split-lists allowance candidate (p100) pooled over {len(names)} cohorts x 1000 games per deck', '',
             '| Deck | ' + ' | '.join(names) + ' | Pooled | m2 p50 pooled |',
             '|---|' + '---:|' * (len(names) + 2)]
    for deck in sorted(net):
        if any(net[deck].values()) or pooled_m2[deck]:
            lines.append(f'| {deck} | ' + ' | '.join(f'{net[deck][n]:+d}' for n in names)
                         + f' | {pooled[deck]:+d} | {pooled_m2[deck]:+d} |')
    lines += ['', f'Pooled classification: {dict(cls)}; pooled worse decks: '
              f'{ {d: v for d, v in pooled.items() if v > 0} or "none"}',
              f'm2 p50 pooled worse decks: { {d: v for d, v in pooled_m2.items() if v > 0} or "none"}',
              f'Earlier games: {len(earlier)}; later games: {len(later)}',
              'Later: ' + ', '.join(f'{d} {s} ({c}) T{o}->T{n}' for c, d, s, o, n in later),
              f'A-only fd: {sorted(fd_only) or "none"}',
              f'Slim-A gains (1541000/1543000) not kept: {len(gains_lost)} '
              + ', '.join(f'{d} {s} ({c}) old T{o} slimA T{a} now T{n}' for c, d, s, o, a, n in gains_lost),
              f'Units vs original (deterministic): {units}',
              f'Trial CPU ms by cohort (this batch only; old arms ran elsewhere): {dict(cpu)}']
    (OUT / 'pooled-table.md').write_text('\n'.join(lines) + '\n')
    result = {'pooled': pooled, 'pooled_m2': pooled_m2, 'per_cohort': net, 'later': later, 'earlier': earlier,
              'fd_only_trial': sorted(fd_only), 'slim_gains_lost': gains_lost, 'units': units,
              'classification': dict(cls), 'meta': meta}
    (OUT / 'result.json').write_text(json.dumps(result, indent=2, default=list) + '\n')
    with gzip.open(OUT / 'all-games.json.gz', 'wt') as stream:
        json.dump(trial, stream, sort_keys=True)
    print('\n'.join(lines))


if __name__ == '__main__':
    main()
