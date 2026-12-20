#!/usr/bin/env python3
"""Per-deck table from b1 (R/A/O arms) and b2 (R audit)."""
import re, sys, math, collections, os
D = '/workspaces/MagicDeckTester/build/scratch/mana-proto-a/replace-gap'
def games(path):
    g = {}
    for l in open(path, errors='replace'):
        if not l.startswith('[mana-play] '): continue
        kv = dict(t.split('=', 1) for t in l.split()[1:] if '=' in t)
        job = kv['job']; arm, deck = job.split('__')[:2]
        g[(arm, deck, int(kv['ggi']))] = kv
    return g
b1 = games(D + '/b1/batch.err')
b2 = games(D + '/b2/batch.err') if os.path.exists(D + '/b2/batch.err') else {}
decks = sorted({k[1] for k in b1 if k[0] in 'RAO'})
def ms(xs):
    n = len(xs); m = sum(xs) / n if n else float('nan')
    se = math.sqrt(sum((x - m) ** 2 for x in xs) / (n - 1) / n) if n > 1 else float('nan')
    return m, se
print('| deck | n | CPU O / A / R (s) | R vs O | R vs A | avg win turn O / A / R | paired R-O (slower/faster) | paired R-A (slower/faster) | R gate asks | gate pay / refuse / nover | R consider asks | consider pay / refuse / nover |')
print('|' + '---|' * 12)
tot = collections.Counter()
for d in decks:
    gis = sorted({k[2] for k in b1 if k[1] == d and k[0] == 'R'})
    gis = [i for i in gis if all((a, d, i) in b1 for a in 'RAO')]
    cpu = {a: sum(int(b1[(a, d, i)]['game_ns']) for i in gis) / 1e9 for a in 'RAO'}
    wt = {a: [int(b1[(a, d, i)]['wt']) for i in gis] for a in 'RAO'}
    def pair(x, y):
        diffs = [p - q for p, q in zip(wt[x], wt[y])]
        m, se = ms(diffs)
        return '%+.2f+-%.2f (%d/%d)' % (m, se, sum(1 for z in diffs if z > 0), sum(1 for z in diffs if z < 0))
    site = {}
    for s in ('gate', 'consider'):
        c = collections.Counter()
        for i in gis:
            v = list(map(int, b1[('R', d, i)][s].split('/')))
            c['asks'] += v[0]; c['pay'] += v[1]; c['ref'] += v[2]; c['nover'] += v[3]; c['memo'] += v[4]
        site[s] = c
        for k, v in c.items(): tot[(s, k)] += v
    f = lambda c: '%.1f%% / %.1f%% / %.2f%%' % tuple(100.0 * c[k] / max(1, c['asks']) for k in ('pay', 'ref', 'nover'))
    print('| %s | %d | %.0f / %.0f / %.0f | %+.0f%% | %+.0f%% | %.2f / %.2f / %.2f | %s | %s | %d | %s | %d | %s |' % (
        d, len(gis), cpu['O'], cpu['A'], cpu['R'], 100 * (cpu['R'] / cpu['O'] - 1), 100 * (cpu['R'] / cpu['A'] - 1),
        *(sum(wt[a]) / len(gis) for a in 'OAR'), pair('R', 'O'), pair('R', 'A'),
        site['gate']['asks'], f(site['gate']), site['consider']['asks'], f(site['consider'])))
if b2:
    print()
    print('| deck | audited games | gate: A pays, applier drops (cert replays) | gate: A refuses, applier pays | consider: A pays, applier drops (cert replays) | consider: A refuses, applier pays | R digest same as b1 |')
    print('|' + '---|' * 7)
    for d in decks:
        gis = sorted(k[2] for k in b2 if k[1] == d)
        out = [d, str(len(gis))]
        for s in ('gate', 'consider'):
            c = collections.Counter()
            for i in gis:
                v = list(map(int, b2[('R', d, i)][s].split('/')))
                c['asks'] += v[0]; c['pd'] += v[6]; c['pdc'] += v[7]; c['rep'] += v[8]
            out += ['%d (%d) of %d asks' % (c['pd'], c['pdc'], c['asks']), '%d' % c['rep']]
        same = sum(1 for i in gis if ('R', d, i) in b1 and b1[('R', d, i)]['fp'] == b2[('R', d, i)]['fp'] and b1[('R', d, i)]['wt'] == b2[('R', d, i)]['wt'])
        out.append('%d/%d' % (same, len(gis)))
        print('| ' + ' | '.join(out) + ' |')
