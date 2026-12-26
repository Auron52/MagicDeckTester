#!/usr/bin/env python3
"""Report of a duel_m2alap_manifest.py batch (docs/design/duel-main2-alap.md): paired per-deck wins, flips, rounds and
CPU per arm, and the ALAP census when the batch ran with MTG_DUEL_ALAP_CENSUS>=1.

usage: duel_m2alap_report.py <batch.err> [--pairs M2:ALAP,BASE:M2,M2:ALAPA]
"""
import argparse, collections, re

KV = re.compile(r'(\w+)=(\S+)')
NAME = re.compile(r'^([A-Z0-9]+)__(\w+?)__(\w+?)__(\d\d)$')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('err')
    ap.add_argument('--pairs', default='BASE:M2,M2:ALAP,M2:ALAPA')
    a = ap.parse_args()
    res, cen = {}, collections.defaultdict(lambda: collections.Counter())
    with open(a.err, errors='replace') as f:
        for line in f:
            if line.startswith('[duel] '):
                d = dict(KV.findall(line))
                res[d['job']] = d
            elif line.startswith('[alap-census] '):
                d = dict(KV.findall(line))
                m = NAME.match(d.get('job', ''))
                if not m:
                    continue
                arm, da, db, _ = m.groups()
                deck = da if d.get('side') == 'A' else db if d.get('side') == 'B' else d.get('side')
                c = cen[(arm, deck)]
                for k in ('m1_keep', 'm1_prune', 'm2_keep', 'm2_prune', 'other'):
                    c[k] += int(d.get(k, 0))
                for kv in d.get('m1_by', '').split(','):
                    if ':' in kv:
                        r, n = kv.split(':')
                        c['by:' + r] += int(n)
    games = collections.defaultdict(dict)
    for job, d in res.items():
        m = NAME.match(job)
        if m:
            arm, da, db, i = m.groups()
            games[(da, db, i)][arm] = d
    arms = sorted({arm for g in games.values() for arm in g})
    decks = sorted({k[0] for k in games} | {k[1] for k in games})
    print(f'results {len(res)}, deals {len(games)}, arms {arms}')
    print('== per-deck wins (both seats) and mean CPU s/game of that deck, by arm')
    for dk in decks:
        row = []
        for arm in arms:
            w = n = 0
            cpu = 0.0
            for (da, db, i), g in games.items():
                if arm not in g or dk not in (da, db):
                    continue
                side = 'A' if da == dk else 'B'
                n += 1
                w += g[arm]['winner'] == side
                cpu += int(g[arm].get(f'{side.lower()}_cpu_ms', 0)) / 1000.0
            row.append(f'{arm} {w}/{n} {cpu / max(n, 1):.0f}s')
        print(f'  {dk:>8}: ' + '   '.join(row))
    for p in a.pairs.split(','):
        x, y = p.split(':')
        if x not in arms or y not in arms:
            continue
        print(f'== {x} -> {y}: paired deals, per deck: flips gained / lost, mean rounds of the deck\'s wins')
        for dk in decks:
            gain, lose, n, rx, ry, nx, ny = [], [], 0, 0, 0, 0, 0
            for (da, db, i), g in sorted(games.items()):
                if x not in g or y not in g or dk not in (da, db):
                    continue
                side = 'A' if da == dk else 'B'
                n += 1
                wx, wy = g[x]['winner'] == side, g[y]['winner'] == side
                if wx and not wy:
                    lose.append(f'{da}v{db}#{i}')
                if wy and not wx:
                    gain.append(f'{da}v{db}#{i}')
                if wx:
                    rx += int(g[x]['round']); nx += 1
                if wy:
                    ry += int(g[y]['round']); ny += 1
            print(f'  {dk:>8}: n={n} net {len(gain) - len(lose):+d}  win rounds {rx / max(nx, 1):.2f}->{ry / max(ny, 1):.2f}'
                  f'  gained {gain}  lost {lose}')
    if cen:
        print('== ALAP census (real casts; main 1 keep reasons)')
        for (arm, dk), c in sorted(cen.items()):
            by = ' '.join(f'{k[3:]}:{v}' for k, v in c.most_common() if k.startswith('by:'))
            print(f'  {arm:>6} {dk:>8}: m1_keep {c["m1_keep"]} m1_prune {c["m1_prune"]} m2_keep {c["m2_keep"]}'
                  f' m2_prune {c["m2_prune"]} other {c["other"]}  [{by}]')


if __name__ == '__main__':
    main()
