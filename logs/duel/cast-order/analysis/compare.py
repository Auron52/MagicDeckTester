#!/usr/bin/env python3
"""Paired report for the EE cast-order A/B (arms generic / draft in ONE manifest). usage: compare.py <dir>"""
import json, math, re, sys, collections
from pathlib import Path
D = Path(sys.argv[1])
jobs = {j['name'] for j in json.loads((D / 'manifest.json').read_text())['jobs']}
kv = re.compile(r'(\w+)=(\S+)')
res = {}
import itertools
for line in itertools.chain(*[f.open(errors='replace') for f in (D / 'out/batch.err', D / 'out/batch2.err') if f.exists()]):
    if line.startswith('[duel] '):
        k = dict(kv.findall(line))
        if k.get('job') in jobs:
            res[k['job']] = {'win': k['winner'] == 'A', 'round': int(k['round']), 'a': int(k['a_cpu_ms']),
                             'b': int(k['b_cpu_ms']), 'dg': k.get('a_digest', '')}
print(f'coverage {len(res)}/{len(jobs)}; missing: {sorted(jobs - set(res))}')
opps = ['stompy', 'merfolk', 'cyclone', 'burn']
def r(arm, opp, i): return res.get(f'CO_{arm}__{opp}__{i:02d}')
print('| opponent | n paired | EE wins generic | EE wins draft | delta | flips +EE/-EE | identical EE games | CPU draft/generic (EE side) |')
print('|---|---|---|---|---|---|---|---|')
tot = collections.Counter(); diffs_all = []; flips = []
for o in opps:
    pairs = [i for i in range(40) if r('generic', o, i) and r('draft', o, i)]
    g = sum(r('generic', o, i)['win'] for i in pairs); d = sum(r('draft', o, i)['win'] for i in pairs)
    diff = [int(r('draft', o, i)['win']) - int(r('generic', o, i)['win']) for i in pairs]; diffs_all += diff
    same = sum(r('draft', o, i)['dg'] == r('generic', o, i)['dg'] for i in pairs)
    ca = sum(r('draft', o, i)['a'] for i in pairs); cg = sum(r('generic', o, i)['a'] for i in pairs)
    n = len(pairs)
    print(f'| {o} | {n} | {g} ({100*g/max(n,1):.1f}%) | {d} ({100*d/max(n,1):.1f}%) | {d-g:+d} | {diff.count(1)}/{diff.count(-1)} | {same}/{n} | {ca/max(cg,1):.3f} |')
    tot.update(n=n, g=g, d=d, ca=ca, cg=cg)
    flips += [(o, i, r('generic', o, i)['round'], r('draft', o, i)['round'], x) for i, x in zip(pairs, diff) if x]
n = len(diffs_all); m = sum(diffs_all) / max(n, 1)
se = math.sqrt(sum((x - m) ** 2 for x in diffs_all) / max(n - 1, 1) / max(n, 1))
print(f'| all | {n} | {tot["g"]} | {tot["d"]} | {tot["d"]-tot["g"]:+d} ({100*m:+.2f}pp, 95% CI [{100*(m-1.96*se):+.2f},{100*(m+1.96*se):+.2f}]) | {diffs_all.count(1)}/{diffs_all.count(-1)} | | {tot["ca"]/max(tot["cg"],1):.3f} |')
for f in flips: print('flip', f[0], f'{f[1]:02d}', f'generic round {f[2]} draft round {f[3]}', 'draft WINS' if f[4] > 0 else 'draft LOSES')
