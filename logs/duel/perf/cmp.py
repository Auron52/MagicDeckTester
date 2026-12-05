#!/usr/bin/env python3
"""Pair [duel] / [duel-cost] lines of duel batch logs by (deck pair, gi) across arms.
usage: cmp.py <name>=<batch.err>[:<job prefix>] ...   (first arm is the reference)"""
import re, sys, collections
def load(path, prefix):
    duel = {}; cost = {}
    for ln in open(path, errors='replace'):
        if ln.startswith('[duel] '):
            d = dict(re.findall(r'(\w+)=(\S+)', ln))
            job = d['job']
            if prefix and not job.startswith(prefix): continue
            key = job.split('__', 1)[1]
            duel[key] = d
        elif ln.startswith('[duel-cost] '):
            d = dict(re.findall(r'(\w+)=(\S+)', ln))
            job = d['job']
            if prefix and not job.startswith(prefix): continue
            key = job.split('__', 1)[1]
            cost[(key, d['side'])] = d
    return duel, cost
arms = []
for a in sys.argv[1:]:
    name, rest = a.split('=', 1)
    path, _, prefix = rest.partition(':')
    arms.append((name, *load(path, prefix)))
ref = arms[0]
keys = sorted(ref[1])
print(f"reference {ref[0]}: {len(keys)} duels")
for name, duel, cost in arms:
    ks = [k for k in keys if k in duel]
    wins = sum(1 for k in ks if duel[k]['winner'] == 'A')
    fu = [cost[(k, 'A')]['fresh'].split('/') for k in ks if (k, 'A') in cost]
    nturn = sum(int(f[0]) for f in fu); units = sum(int(f[1]) for f in fu); cpu = sum(int(f[2]) for f in fu)
    bdev = [cost[(k, 'B')]['dev'].split('/') for k in ks if (k, 'B') in cost]
    adev = [cost[(k, 'A')]['dev'].split('/') for k in ks if (k, 'A') in cost]
    bdalt = sum(int(cost[(k, 'B')]['dalt']) for k in ks if (k, 'B') in cost)
    adalt = sum(int(cost[(k, 'A')]['dalt']) for k in ks if (k, 'A') in cost)
    line = (f"{name}: n={len(ks)} EE wins={wins} fresh turns={nturn} units/turn={units/max(1,nturn):.0f} "
            f"cpu_ms/turn={cpu/max(1,nturn):.0f} A-forecast cpu_s={sum(int(x[1]) for x in adev)/1000:.0f} "
            f"B-forecast-of-EE cpu_s={sum(int(x[1]) for x in bdev)/1000:.0f} dalt A={adalt} B={bdalt}")
    if name != ref[0]:
        same = sum(1 for k in ks if duel[k]['a_digest'] == ref[1][k]['a_digest'] and duel[k]['b_digest'] == ref[1][k]['b_digest'])
        flips = [(k, ref[1][k]['winner'], duel[k]['winner']) for k in ks if duel[k]['winner'] != ref[1][k]['winner']]
        w2l = sum(1 for f in flips if f[1] == 'A'); l2w = sum(1 for f in flips if f[2] == 'A')
        line += f" | identical={same}/{len(ks)} winner flips={len(flips)} (EE win->not {w2l}, not->win {l2w})"
        for f in flips: line += f"\n    {f[0]}: {f[1]} -> {f[2]}"
    print(line)
