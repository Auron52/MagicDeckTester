#!/usr/bin/env python3
"""exp5 summary (eighth duel agent): EE win share per arm per deck, paired vs R0, side CPU, response / forecast counts.
usage: exp5_summary.py <exp5 batch.err> [<exp4 batch.err>]
Arms: R0 (respond off = exp4's R), RW (respond on), RD (develop on), RDW (both). With exp4 given: R0 vs exp4's R
digest identity (pairs whose a_digest/b_digest/winner differ)."""
import sys, collections, math
def load(path):
    by = collections.defaultdict(dict); dig = {}; cost = collections.defaultdict(lambda: collections.Counter())
    for l in open(path):
        if l.startswith('[duel] '):
            d = dict(kv.split('=', 1) for kv in l.split()[1:])
            arm, deck, pair = d['job'].split('__')
            win = d['winner'] == 'A' and int(d['round']) <= 12
            by[deck].setdefault(arm, {})[pair] = (win, (int(d['a_cpu_ms']) + int(d['b_cpu_ms'])) / 1000.0)
            dig[(arm, deck, pair)] = (d['a_digest'], d['b_digest'], d['winner'], d['round'])
        elif l.startswith('[duel-cost] '):
            d = dict(kv.split('=', 1) for kv in l.split()[1:] if '=' in kv)
            arm = d['job'].split('__')[0]
            if 'rsp' in d:
                w, f, lw = d['rsp'].split('/'); n, c, a = d['dev'].split('/')
                k = cost[(arm, d['side'])]
                k['wave'] += int(w); k['fov'] += int(f); k['la_wave'] += int(lw)
                k['dev_n'] += int(n); k['dev_ms'] += int(c); k['dev_added'] += int(a); k['duels'] += 1
    return by, dig, cost
def paired(x, y):
    common = sorted(set(x) & set(y))
    if not common: return None
    dif = [int(y[p][0]) - int(x[p][0]) for p in common]
    m = sum(dif) / len(dif)
    sd = math.sqrt(sum((v - m) ** 2 for v in dif) / max(1, len(dif) - 1))
    return 100 * m, 100 * sd / math.sqrt(len(dif)), sum(1 for v in dif if v > 0), sum(1 for v in dif if v < 0)
new, dig, cost = load(sys.argv[1])
arms = ['R0', 'RW', 'RD', 'RDW', 'RL0D']
comps = [('R0', 'RW'), ('R0', 'RD'), ('R0', 'RDW'), ('RL0D', 'RD')]
hdr = ['deck'] + [f'{a} %' for a in arms] + [f'{b}-{a} pp (se, +/-)' for a, b in comps] + ['CPU s/duel ' + ' / '.join(arms)]
print('| ' + ' | '.join(hdr) + ' |'); print('|' + '---|' * len(hdr))
tot = collections.defaultdict(list); allp = collections.defaultdict(lambda: [0, 0, 0])
for deck in sorted(new):
    row = [deck]
    for a in arms:
        r = new[deck].get(a)
        row.append(f"{100*sum(v[0] for v in r.values())/len(r):.1f}" if r else '-')
        if r: tot[a].append(100 * sum(v[0] for v in r.values()) / len(r))
    for a, b in comps:
        p = paired(new[deck].get(a, {}), new[deck].get(b, {}))
        row.append(f"{p[0]:+.1f} ({p[1]:.1f}, {p[2]}/{p[3]})" if p else '-')
        if p: allp[(a, b)][0] += p[2]; allp[(a, b)][1] += p[3]
    cs = []
    for a in arms:
        r = new[deck].get(a)
        cs.append(f"{sum(v[1] for v in r.values())/len(r):.1f}" if r else '-')
    row.append(' / '.join(cs))
    print('| ' + ' | '.join(row) + ' |')
print()
for a in arms:
    if tot[a]: print(f"{a}: equal-weight mean over {len(tot[a])} decks = {sum(tot[a])/len(tot[a]):.1f}%")
for (a, b) in allp: print(f"{b} vs {a}: pairs won-not-lost {allp[(a, b)][0]}, lost-not-won {allp[(a, b)][1]}")
print()
for (arm, side), k in sorted(cost.items()):
    print(f"{arm} side {side}: duels {k['duels']} wave_exiles {k['wave']} fov {k['fov']} lookahead_wave {k['la_wave']} "
          f"forecasts {k['dev_n']} forecast_cpu_s {k['dev_ms']/1000:.0f} forecast_added {k['dev_added']}")
if len(sys.argv) > 2:
    _, old, _ = load(sys.argv[2])
    same = diff = 0; ex = []
    for (arm, deck, pair), v in dig.items():
        if arm != 'R0': continue
        o = old.get(('R', deck, pair))
        if o is None: continue
        if o == v: same += 1
        else:
            diff += 1
            if len(ex) < 10: ex.append(f"{deck}__{pair}")
    print(f"\nR0 vs exp4 R identity: {same} identical, {diff} differ {ex}")
