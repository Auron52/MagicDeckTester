#!/usr/bin/env python3
"""exp4 summary (seventh duel agent): EE win share per arm per deck, paired differences, side CPU per duel.
usage: exp4_summary.py <exp4 batch.err> [<exp3 batch.err>]
Pairs: R/Ra/Bnk vs B; RL0 (land_life rule), RP (block_prune on), RV0 (vexing rule) vs R; with exp3 given, each of
B and R vs the SAME arm in exp3 (old binary: no channel fix, land life rule, passive Devil)."""
import sys, collections, math
def load(path):
    by = collections.defaultdict(dict)
    for l in open(path):
        if not l.startswith('[duel] '): continue
        d = dict(kv.split('=', 1) for kv in l.split()[1:])
        arm, deck, pair = d['job'].split('__')
        win = d['winner'] == 'A' and int(d['round']) <= 12
        by[deck].setdefault(arm, {})[pair] = (win, (int(d['a_cpu_ms']) + int(d['b_cpu_ms'])) / 1000.0)
    return by
def paired(x, y):
    common = sorted(set(x) & set(y))
    if not common: return None
    dif = [int(y[p][0]) - int(x[p][0]) for p in common]
    m = sum(dif) / len(dif)
    sd = math.sqrt(sum((v - m) ** 2 for v in dif) / max(1, len(dif) - 1))
    return 100 * m, 100 * sd / math.sqrt(len(dif)), sum(1 for v in dif if v)
new = load(sys.argv[1]); old = load(sys.argv[2]) if len(sys.argv) > 2 else None
arms = ['B', 'R', 'Ra', 'Bnk', 'RL0', 'RP', 'RV0']
comps = [('B', 'R'), ('B', 'Ra'), ('B', 'Bnk'), ('R', 'RL0'), ('R', 'RP'), ('R', 'RV0')]
hdr = ['deck'] + [f'{a} %' for a in arms] + [f'{b}-{a} pp (se)' for a, b in comps]
if old: hdr += ['B-B3 pp (se, flips)', 'R-R3 pp (se, flips)']
hdr += ['side CPU s/duel R / RP']
print('| ' + ' | '.join(hdr) + ' |'); print('|' + '---|' * len(hdr))
tot = collections.defaultdict(list); tot_old = collections.defaultdict(list)
for deck in sorted(new):
    row = [deck]
    for a in arms:
        r = new[deck].get(a)
        row.append(f"{100*sum(v[0] for v in r.values())/len(r):.1f}" if r else '-')
        if r: tot[a].append(100 * sum(v[0] for v in r.values()) / len(r))
    for a, b in comps:
        p = paired(new[deck].get(a, {}), new[deck][b]) if b in new[deck] else None
        row.append(f"{p[0]:+.1f} ({p[1]:.1f})" if p else '-')
    if old:
        for a in ('B', 'R'):
            o = old.get(deck, {}).get(a)
            p = paired(o, new[deck].get(a, {})) if o else None
            row.append(f"{p[0]:+.1f} ({p[1]:.1f}, {p[2]})" if p else '-')
            if o: tot_old[a].append(100 * sum(v[0] for v in o.values()) / len(o))
    cs = []
    for a in ('R', 'RP'):
        r = new[deck].get(a)
        cs.append(f"{sum(v[1] for v in r.values())/len(r):.1f}" if r else '-')
    row.append(' / '.join(cs))
    print('| ' + ' | '.join(row) + ' |')
print()
for a in arms:
    if tot[a]: print(f"{a}: equal-weight mean over {len(tot[a])} decks = {sum(tot[a])/len(tot[a]):.1f}%")
for a in tot_old: print(f"exp3 {a}: equal-weight mean over {len(tot_old[a])} decks = {sum(tot_old[a])/len(tot_old[a]):.1f}%")
