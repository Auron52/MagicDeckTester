#!/usr/bin/env python3
"""Win-probability A/B report: report.py <dir with batch.err> -- per arm vs BASE, paired by deal (side A = treated deck)."""
import re, sys, math, collections
d = sys.argv[1]
res = {}
seg = open(d + '/batch.err', errors='replace').read().split('=== bigq attempt')
for s in seg:   # later attempts override (a killed game prints nothing)
    for l in s.split('\n'):
        m = re.match(r'\[duel\] job=WPAB__(\w+)__(\w+)__(\d+)__(\w+) .*winner=(\w+) round=(\d+).*units=(\d+) a_cpu_ms=(\d+) b_cpu_ms=(\d+)', l)
        if m:
            a, b, deal, arm, w, r, u, ac, bc = m.groups()
            res[(a, b, deal, arm)] = dict(win=(w == 'A'), units=int(u), acpu=int(ac), bcpu=int(bc), round=int(r))
arms = sorted({k[3] for k in res})
def ci(p, n):
    if n == 0: return (0, 0)
    z = 1.96; den = 1 + z*z/n; c = (p + z*z/(2*n)) / den; h = z*math.sqrt(p*(1-p)/n + z*z/(4*n*n)) / den
    return (c - h, c + h)
print('jobs done:', len(res), {a: sum(1 for k in res if k[3] == a) for a in arms})
for arm in arms:
    if arm == 'BASE': continue
    rows = collections.defaultdict(list); deck = collections.defaultdict(list)
    for (a, b, deal, ar), v in res.items():
        if ar != arm or (a, b, deal, 'BASE') not in res: continue
        bv = res[(a, b, deal, 'BASE')]
        t = (v['win'], bv['win'], v['acpu'], bv['acpu'], v['units'], bv['units'])
        rows[(a, b)].append(t); deck[a].append(t)
    print(f'\n== {arm} vs BASE (side A treated; paired by deal)')
    print(f'{"pairing":22s} n  win%arm win%base  diff  [95% CI paired]  flips+/-  A-cpu ratio')
    allt = []
    for key in sorted(rows):
        t = rows[key]; allt += t; n = len(t)
        wa = sum(x[0] for x in t)/n; wb = sum(x[1] for x in t)/n
        dif = [x[0]-x[1] for x in t]; md = sum(dif)/n
        sd = math.sqrt(sum((x-md)**2 for x in dif)/max(1, n-1)); h = 1.96*sd/math.sqrt(n)
        print(f'{key[0]+"-"+key[1]:22s}{n:2d}  {wa:6.2f}  {wb:6.2f}  {md:+.2f}  [{md-h:+.2f},{md+h:+.2f}]  {sum(1 for x in dif if x>0)}/{sum(1 for x in dif if x<0)}  {sum(x[2] for x in t)/max(1,sum(x[3] for x in t)):.2f}')
    for name, grp in [('per deck (as A)', deck)]:
        print(f'-- {name}')
        for k in sorted(grp):
            t = grp[k]; n = len(t); dif = [x[0]-x[1] for x in t]; md = sum(dif)/n
            sd = math.sqrt(sum((x-md)**2 for x in dif)/max(1, n-1)); h = 1.96*sd/math.sqrt(n)
            print(f'   {k:10s} n={n:3d} arm {sum(x[0] for x in t)/n:.3f} base {sum(x[1] for x in t)/n:.3f} diff {md:+.3f} [{md-h:+.3f},{md+h:+.3f}] cpuA x{sum(x[2] for x in t)/max(1,sum(x[3] for x in t)):.2f} units x{sum(x[4] for x in t)/max(1,sum(x[5] for x in t)):.2f}')
    n = len(allt)
    if n:
        dif = [x[0]-x[1] for x in allt]; md = sum(dif)/n; sd = math.sqrt(sum((x-md)**2 for x in dif)/max(1, n-1))
        print(f'ALL n={n} arm {sum(x[0] for x in allt)/n:.3f} base {sum(x[1] for x in allt)/n:.3f} diff {md:+.3f} +-{1.96*sd/math.sqrt(n):.3f}  flips +{sum(1 for x in dif if x>0)} -{sum(1 for x in dif if x<0)}  A cpu x{sum(x[2] for x in allt)/max(1,sum(x[3] for x in allt)):.2f}  units x{sum(x[4] for x in allt)/max(1,sum(x[5] for x in allt)):.2f}')
