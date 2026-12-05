#!/usr/bin/env python3
"""exp6 summary: EE win share per arm per deck (set 1 = exp5 pairs, set 2 = new pairs 'n', both), paired deltas,
CPU per side, forecast / counterfactual / pitch counters; C vs exp5 RDW on set 1 (the rebase's blocking change).
usage: summary.py <exp6 batch.err> <exp5 batch.err>"""
import sys, collections, math
def load(path):
    by = collections.defaultdict(dict); cost = collections.defaultdict(collections.Counter)
    for l in open(path):
        if l.startswith('[duel] '):
            d = dict(kv.split('=', 1) for kv in l.split()[1:])
            arm, deck, pair = d['job'].split('__')
            by[deck].setdefault(arm, {})[pair] = (d['winner'] == 'A' and int(d['round']) <= 12,
                                                   int(d['a_cpu_ms']) / 1000.0, int(d['b_cpu_ms']) / 1000.0)
        elif l.startswith('[duel-cost] '):
            d = dict(kv.split('=', 1) for kv in l.split()[1:] if '=' in kv)
            arm = d['job'].split('__')[0]; k = cost[(arm, d['side'])]
            n, c, a = d['dev'].split('/'); k['dev_n'] += int(n); k['dev_ms'] += int(c); k['duels'] += 1
            k['dalt'] += int(d.get('dalt', 0))
            if 'pitch' in d: pn, pt = d['pitch'].split('/'); k['pitch'] += int(pn); k['pitch_ties'] += int(pt)
            w, f, lw = d['rsp'].split('/'); k['wave'] += int(w); k['fov'] += int(f)
    return by, cost
def paired(x, y):
    common = sorted(set(x) & set(y))
    if not common: return None
    dif = [int(y[p][0]) - int(x[p][0]) for p in common]
    m = sum(dif) / len(dif); sd = math.sqrt(sum((v - m) ** 2 for v in dif) / max(1, len(dif) - 1))
    return 100 * m, 100 * sd / math.sqrt(len(dif)), sum(v > 0 for v in dif), sum(v < 0 for v in dif), len(common)
new, cost = load(sys.argv[1]); old, _ = load(sys.argv[2])
arms = ['C', 'A', 'AF']; comps = [('C', 'A'), ('C', 'AF'), ('A', 'AF')]
creature = {'critter', 'creature_giving', 'cyclone', 'dragons', 'elementals', 'giants', 'merfolk', 'spirits', 'stompy',
            'pd', 'antilife', 'mill'}
def sel(r, which):
    if r is None: return {}
    return {p: v for p, v in r.items() if which == 'all' or (which == 'n') == p.endswith('n')}
for which in ('all', '1', 'n'):
    print(f'\n### pairs: {which}')
    hdr = ['deck'] + [f'{a} %' for a in arms] + [f'{b}-{a} pp (se, +/-)' for a, b in comps] + ['EE CPU s/duel ' + '/'.join(arms)]
    print('| ' + ' | '.join(hdr) + ' |'); print('|' + '---|' * len(hdr))
    tot = collections.defaultdict(list); allp = collections.defaultdict(lambda: [0, 0])
    for deck in sorted(new):
        row = [deck]
        for a in arms:
            r = sel(new[deck].get(a), which)
            row.append(f"{100*sum(v[0] for v in r.values())/len(r):.1f} ({len(r)})" if r else '-')
            if r: tot[a].append(100 * sum(v[0] for v in r.values()) / len(r))
        for a, b in comps:
            p = paired(sel(new[deck].get(a), which), sel(new[deck].get(b), which))
            row.append(f"{p[0]:+.1f} ({p[1]:.1f}, {p[2]}/{p[3]})" if p else '-')
            if p: allp[(a, b)][0] += p[2]; allp[(a, b)][1] += p[3]
        row.append('/'.join(f"{sum(v[1] for v in sel(new[deck].get(a), which).values())/max(1,len(sel(new[deck].get(a), which))):.1f}" for a in arms))
        print('| ' + ' | '.join(row) + ' |')
    for a in arms:
        if tot[a]: print(f"{a}: equal-weight mean over {len(tot[a])} decks = {sum(tot[a])/len(tot[a]):.1f}%")
    for (a, b), v in allp.items(): print(f"{b} vs {a}: pairs won-not-lost {v[0]}, lost-not-won {v[1]}")
print('\n### C vs exp5 RDW (set 1; the rebase: blocking changes)')
tot = 0; same = 0; pc = [0, 0]
for deck in sorted(new):
    c = sel(new[deck].get('C'), '1'); o = old.get(deck, {}).get('RDW', {})
    p = paired(o, c)
    if p: print(f"{deck}: exp5 RDW {100*sum(v[0] for v in o.values())/len(o):.1f} -> C {100*sum(v[0] for v in c.values())/len(c):.1f} ({p[0]:+.1f}, se {p[1]:.1f}, {p[2]}/{p[3]})"); pc[0] += p[2]; pc[1] += p[3]
print(f"won-not-lost {pc[0]}, lost-not-won {pc[1]}")
print()
for (arm, side), k in sorted(cost.items()):
    print(f"{arm} side {side}: duels {k['duels']} forecasts {k['dev_n']} forecast_cpu_s {k['dev_ms']//1000} "
          f"alt_turns {k['dalt']} wave {k['wave']} fov {k['fov']} pitch {k['pitch']} pitch_ties {k['pitch_ties']}")
