#!/usr/bin/env python3
"""CPU table of make_cpu_manifest.py's batch: per deck off vs on (thread CPU, units, avg win turn, per-chunk outcome
agreement). usage: cpu_compare.py OUT [--ref V2OUT]  (--ref: digests of the `on` chunks against v2's noshadow arm)"""
import re, sys, collections
pat = re.compile(r'^(\w+?)__(off|on|noshadow|shadow)__c?i?(\d+): played=(\d+) avg=([\d.]+) digest=(\w+) ms=(\d+) units=(\d+) cpu=(\d+)')
def load(f):
    r = {}
    for l in open(f, errors='replace'):
        m = pat.match(l)
        if m:
            k, arm, c, pl, avg, dg, ms, u, cpu = m.groups()
            r[(k, arm, int(c))] = dict(played=int(pl), avg=float(avg), dig=dg, units=int(u), cpu=int(cpu))
    return r
jobs = load(sys.argv[1])
agg = collections.defaultdict(collections.Counter)
for (k, arm, c), j in jobs.items():
    a = agg[(k, arm)]; a['cpu'] += j['cpu']; a['units'] += j['units']; a['games'] += j['played']; a['turns'] += j['avg'] * j['played']
print(f'{"deck":28s} {"games":>5s} {"off s":>8s} {"on s":>8s} {"release":>8s} {"units":>7s} {"turns off":>9s} {"on":>6s} {"chunks same outcome":>19s}')
T = collections.Counter()
for k in sorted({k for k, _ in agg}):
    o, n = agg[(k, 'off')], agg[(k, 'on')]
    same = sum(1 for (kk, arm, c), j in jobs.items() if kk == k and arm == 'on' and (k, 'off', c) in jobs
               and jobs[(k, 'off', c)]['avg'] == j['avg'])
    nch = sum(1 for (kk, arm, c) in jobs if kk == k and arm == 'on')
    T['off'] += o['cpu']; T['on'] += n['cpu']
    print(f'{k:28s} {n["games"]:5d} {o["cpu"]/1000:8.1f} {n["cpu"]/1000:8.1f} {100*(n["cpu"]/max(1,o["cpu"])-1):+7.1f}% {100*(n["units"]/max(1,o["units"])-1):+6.2f}%'
          f' {o["turns"]/max(1,o["games"]):9.3f} {n["turns"]/max(1,n["games"]):6.3f} {same:9d}/{nch}')
print(f'{"TOTAL":28s} {"":5s} {T["off"]/1000:8.1f} {T["on"]/1000:8.1f} {100*(T["on"]/max(1,T["off"])-1):+7.1f}%')
if '--ref' in sys.argv:
    ref = load(sys.argv[sys.argv.index('--ref') + 1])
    eq = ne = 0
    for (k, arm, c), j in ref.items():
        if arm != 'noshadow' or (k, 'on', c) not in jobs: continue
        x = jobs[(k, 'on', c)]
        if (x['dig'], x['units']) == (j['dig'], j['units']): eq += 1
        else: ne += 1; print('  ref differs:', k, c, j['dig'], j['units'], '->', x['dig'], x['units'])
    print(f'identity vs ref (noshadow arm): {eq} equal (digest+units), {ne} differ')
