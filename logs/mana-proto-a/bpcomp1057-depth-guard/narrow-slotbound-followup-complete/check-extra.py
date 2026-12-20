#!/usr/bin/env python3
"""Score the S10 extra paired blocks (1552000, 1553000): both arms in ONE batch, so each block's A-off arm is its own
original. Pools the per-deck net with S10's seven-block result. argv[1] = destination; RUN env overrides the run dir."""
import gzip, json, os, re, sys
from collections import Counter, defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
RUN = Path(os.environ.get('RUN', '/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s10-extra-1552-1553'))
FD = re.compile(r'^\[fd-diverge\] seed=(\d+) job=(\S+)')
ROW = re.compile(r'^([^:]+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')
BLOCKS = ('1552000', '1553000')
score = lambda t: t if t > 0 else 9


def main():
    dest = Path(sys.argv[1]); dest.mkdir(parents=True, exist_ok=True)
    meta = json.loads((RUN / 'meta.json').read_text())
    assert meta.get('engine_exit') == 0, meta.get('status')
    batch = (RUN / 'batch.out').read_text()
    assert '=== BATCH done (27600 jobs, 276000 games) ===' in batch
    cost = defaultdict(lambda: defaultdict(int))
    for line in batch.splitlines():
        m = ROW.fullmatch(line)
        if m:
            block, arm, rest = m.group(1).split('__', 2)
            deck = rest.rsplit('_alpha_bloom_c', 1)[0]
            for k in ((block[1:], arm), ('all', arm), (deck, arm)):
                cost[k]['cpu'] += int(m.group(4)); cost[k]['units'] += int(m.group(3))
    games = {'trial': defaultdict(lambda: defaultdict(dict)), 'old': defaultdict(lambda: defaultdict(dict))}
    for wins in sorted((RUN / 'wins').glob('k*__*.wins')):
        name = wins.name[:-5]
        block, arm, rest = name.split('__', 2)
        deck = rest.rsplit('_alpha_bloom_c', 1)[0]
        for line in wins.read_text().splitlines():
            seed, wt, digest = line.split()
            games[arm][block[1:]][deck][seed] = {'wt': int(wt), 'digest': digest}
    fd = {'trial': set(), 'old': set()}
    for line in (RUN / 'batch.err').read_text().splitlines():
        m = FD.match(line)
        if m:
            seed, name = m.groups()
            block, arm, rest = name.split('__', 2)
            fd[arm].add((block[1:], rest.rsplit('_alpha_bloom_c', 1)[0], int(seed)))
    net = defaultdict(dict); later, earlier = [], []
    for b in BLOCKS:
        old, new = games['old'][b], games['trial'][b]
        assert set(old) == set(new) and len(new) == 69, b
        for deck in sorted(new):
            assert set(new[deck]) == set(old[deck]) and len(new[deck]) == 1000, (b, deck)
            tot = 0
            for seed in sorted(new[deck]):
                o, n = old[deck][seed]['wt'], new[deck][seed]['wt']
                sh = score(n) - score(o); tot += sh
                (later if sh > 0 else earlier if sh < 0 else []).append((b, deck, int(seed), o, n))
            net[deck][b] = tot
    s10 = json.loads((HERE / 's10_p100_pooled/result.json').read_text())['pooled']
    pooled9 = {d: s10[d] + sum(net[d].values()) for d in net}
    extra = {d: sum(net[d].values()) for d in net}
    pct = lambda k, f: round(100.0 * (cost[k + ('trial',)][f] - cost[k + ('old',)][f]) / cost[k + ('old',)][f], 2)
    cpu = {b: {'cpu_pct': pct((b,), 'cpu'), 'units_pct': pct((b,), 'units'),
               'old_cpu': cost[(b, 'old')]['cpu'], 'trial_cpu': cost[(b, 'trial')]['cpu']} for b in BLOCKS + ('all',)}
    per_deck_cpu = {d: pct((d,), 'cpu') for d in net}
    fd_only = sorted(fd['trial'] - fd['old'])
    cls = lambda m: dict(Counter('better' if v < 0 else 'worse' if v > 0 else 'tie' for v in m.values()))
    res = {'per_block': net, 'extra_net': extra, 'pooled9': pooled9, 'later': later, 'earlier_count': len(earlier),
           'fd_only_trial': fd_only, 'fd_counts': {a: len(v) for a, v in fd.items()}, 'cost': cpu,
           'per_deck_cpu_pct': per_deck_cpu, 'classification_extra': cls(extra), 'classification_pooled9': cls(pooled9),
           'meta': meta}
    (dest / 'result.json').write_text(json.dumps(res, indent=1, sort_keys=True) + '\n')
    L = [f'# S10 extra blocks 1552000 / 1553000 (same-batch A-off arm)', '',
         f'Extra blocks: {cls(extra)}; total {sum(extra.values()):+d}. Pooled over 9 blocks (621,000 games per arm): '
         f'{cls(pooled9)}; total {sum(pooled9.values()):+d}.', '',
         'CPU / units (trial vs same-batch A-off): ' + '; '.join(f"{b} CPU {c['cpu_pct']:+.2f}% units {c['units_pct']:+.2f}%"
                                                                 for b, c in cpu.items()), '',
         f'A-later games: {len(later)}; A-earlier: {len(earlier)}; A-only fd: {len(fd_only)} {fd_only}', '',
         '| Deck | 1552000 | 1553000 | extra | S10 7 blocks | pooled 9 | CPU % |', '|---|---:|---:|---:|---:|---:|---:|']
    for d in sorted(net, key=lambda d: pooled9[d]):
        if extra[d] or pooled9[d]:
            L.append(f'| {d} | {net[d]["1552000"]:+d} | {net[d]["1553000"]:+d} | {extra[d]:+d} | {s10[d]:+d} | '
                     f'{pooled9[d]:+d} | {per_deck_cpu[d]:+.1f} |')
    L += ['', 'Later games:', ''] + [f'* {b} {d} {s}: T{o} -> T{n}' for b, d, s, o, n in later]
    (dest / 'table.md').write_text('\n'.join(L) + '\n')
    print('\n'.join(L))


main()
