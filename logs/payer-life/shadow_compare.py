#!/usr/bin/env python3
"""The shadow's pooled batch (make_shadow_manifest.py): identity of `shadow` against `noshadow` per job (digest, avg,
units), and the CPU table per deck over the `c` part (off / noshadow / shadow). usage: shadow_compare.py OUT [OUT2...]"""
import re, sys, collections
pat = re.compile(r'^(\w+?)__(off|noshadow|shadow)__([ci])(\d+): played=(\d+) avg=([\d.]+) digest=(\w+) ms=(\d+) units=(\d+) cpu=(\d+)')
jobs = {}
for f in sys.argv[1:]:
    for l in open(f, errors='replace'):
        m = pat.match(l)
        if m:
            k, arm, part, c, pl, avg, dg, ms, u, cpu = m.groups()
            jobs[(k, arm, part, c)] = dict(played=int(pl), avg=float(avg), dig=dg, ms=int(ms), units=int(u), cpu=int(cpu))
same = diff = udiff = missing = 0
bad = []
for (k, arm, part, c), j in sorted(jobs.items()):
    if arm != 'shadow':
        continue
    b = jobs.get((k, 'noshadow', part, c))
    if b is None:
        missing += 1
        continue
    if b['dig'] == j['dig'] and b['avg'] == j['avg'] and b['played'] == j['played']:
        same += 1
    else:
        diff += 1
        bad.append(f'{k} {part}{c}: noshadow {b["dig"]} {b["avg"]} / shadow {j["dig"]} {j["avg"]}')
    if b['units'] != j['units']:
        udiff += 1
        bad.append(f'{k} {part}{c}: units noshadow {b["units"]} shadow {j["units"]}')
games = sum(j['played'] for (k, a, p, c), j in jobs.items() if a == 'shadow')
print(f'identity: {same} jobs identical, {diff} differ, {udiff} with different units, {missing} unpaired; {games} games per arm')
for x in bad[:40]:
    print('  ', x)
cpu = collections.defaultdict(lambda: collections.Counter())
for (k, arm, part, c), j in jobs.items():
    if part == 'c':
        cpu[k][arm] += j['cpu']; cpu[k][arm + '_g'] += j['played']; cpu[k][arm + '_u'] += j['units']
print(f'\n{"deck":28s} {"games":>5s} {"off s":>8s} {"noshadow s":>10s} {"shadow s":>9s} {"release cost before":>20s} {"after":>8s} {"check saves":>11s}')
for k in sorted(cpu):
    a = cpu[k]
    off, ns, sh = a['off'] / 1000, a['noshadow'] / 1000, a['shadow'] / 1000
    if not off:
        print(f'{k:28s} {a["shadow_g"]:5d} {"-":>8s} {ns:10.1f} {sh:9.1f} {"-":>20s} {"-":>8s} {100 * (sh / max(ns, 1e-9) - 1):+10.1f}%')
        continue
    print(f'{k:28s} {a["shadow_g"]:5d} {off:8.1f} {ns:10.1f} {sh:9.1f} {100 * (ns / off - 1):+19.1f}% {100 * (sh / off - 1):+7.1f}% {100 * (sh / ns - 1):+10.1f}%')
