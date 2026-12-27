#!/usr/bin/env python3
"""Sum the side-by-side batch per (deck, arm): cpu, units, avg turn; check memo vs nomemo digests chunk by chunk."""
import re, sys, collections
rows = collections.defaultdict(lambda: dict(cpu=0, units=0, played=0, tsum=0.0))
dig = {}
for line in open(sys.argv[1]):
    m = re.match(r'(\S+)__(off|nomemo|memo|both|final)__c(\d+): played=(\d+) avg=([\d.]+) digest=(\S+) ms=\d+ units=(\d+) cpu=(\d+)', line)
    if not m:
        continue
    deck, arm, c, played, avg, d, units, cpu = m.groups()
    r = rows[(deck, arm)]
    r['cpu'] += int(cpu); r['units'] += int(units); r['played'] += int(played); r['tsum'] += float(avg) * int(played)
    dig[(deck, arm, c)] = d
decks = sorted({k[0] for k in rows})
print(f"{'deck':28s} {'arm':7s} {'games':>5s} {'avg':>7s} {'cpu_s':>9s} {'vs off':>8s} {'units':>10s}")
for deck in decks:
    off = rows[(deck, 'off')]['cpu'] or 1
    for arm in ('off', 'nomemo', 'memo', 'both', 'final'):
        r = rows[(deck, arm)]
        if not r['played']:
            continue
        print(f"{deck:28s} {arm:7s} {r['played']:5d} {r['tsum']/r['played']:7.4f} {r['cpu']/1000:9.1f} {100*(r['cpu']/off-1):+7.1f}% {r['units']:10d}")
    nm = rows[(deck, 'nomemo')]['cpu']
    for arm in ('memo', 'both', 'final'):
        mm = rows[(deck, arm)]['cpu']
        if nm and mm:
            print(f"{'':28s} {arm} vs nomemo cpu {100*(mm/nm-1):+.1f}%")
for arm in ('memo', 'both'):
    bad = [(d, c) for (d, a, c) in dig if a == arm and dig.get((d, 'nomemo', c)) != dig[(d, arm, c)]]
    n = sum(1 for k in dig if k[1] == arm)
    print(f"digest identity {arm} vs nomemo: {n - len(bad)}/{n} chunks identical" + (f"; DIFFER: {bad}" if bad else ""))
