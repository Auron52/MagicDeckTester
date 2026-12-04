#!/usr/bin/env python3
"""exp3 summary: EE win share per arm per deck (B / R / Ra / Bnk), paired differences vs B, CPU per duel.
usage: exp3_summary.py <batch.err> [<batch.out>]  (merged segments)."""
import sys, collections, math, re
err = sys.argv[1]
duel = {}
for l in open(err):
    if l.startswith('[duel] '):
        d = dict(kv.split('=', 1) for kv in l.split()[1:])
        duel[d['job']] = d
cost = collections.defaultdict(float)
for l in open(err):
    if l.startswith('[duel] '):
        d = dict(kv.split('=', 1) for kv in l.split()[1:])
        cost[d['job']] = (int(d['a_cpu_ms']) + int(d['b_cpu_ms'])) / 1000.0
by = collections.defaultdict(dict)   # (deck) -> arm -> {pair: win}
for job, d in duel.items():
    arm, deck, pair = job.split('__')
    win = d['winner'] == 'A' and int(d['round']) <= 12
    by[deck].setdefault(arm, {})[pair] = (win, cost[job], int(d['round']))
arms = ['B', 'R', 'Ra', 'Bnk']
print('| deck | ' + ' | '.join(f'{a} win% (n)' for a in arms) + ' | R-B pp (se) | Ra-B pp (se) | Bnk-B pp (se) | CPU s/duel B / R / Ra |')
print('|' + '---|' * (2 + len(arms) + 3))
tot = collections.defaultdict(list)
def paired(x, y):
    common = sorted(set(x) & set(y))
    if not common: return None
    dif = [int(y[p][0]) - int(x[p][0]) for p in common]
    m = sum(dif) / len(dif)
    sd = math.sqrt(sum((v - m) ** 2 for v in dif) / max(1, len(dif) - 1))
    return 100 * m, 100 * sd / math.sqrt(len(dif)), len(common)
for deck in sorted(by):
    row = [deck]
    for a in arms:
        r = by[deck].get(a)
        row.append(f"{100*sum(v[0] for v in r.values())/len(r):.1f} ({len(r)})" if r else '-')
        if r: tot[a].append(100 * sum(v[0] for v in r.values()) / len(r))
    for a in ('R', 'Ra', 'Bnk'):
        p = paired(by[deck].get('B', {}), by[deck].get(a, {})) if a in by[deck] else None
        row.append(f"{p[0]:+.1f} ({p[1]:.1f})" if p else '-')
    cs = []
    for a in ('B', 'R', 'Ra'):
        r = by[deck].get(a)
        cs.append(f"{sum(v[1] for v in r.values())/len(r):.1f}" if r else '-')
    row.append(' / '.join(cs))
    print('| ' + ' | '.join(row) + ' |')
print()
for a in arms:
    if tot[a]: print(f"{a}: equal-weight mean over {len(tot[a])} decks = {sum(tot[a])/len(tot[a]):.1f}%")
