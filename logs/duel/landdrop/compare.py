#!/usr/bin/env python3
"""Paired report for a land-drop prune batch (arms ctl / p1 / p2 in ONE manifest).
usage: compare.py <dir>   (reads <dir>/manifest.json, <dir>/out/batch.err, <dir>/out/*.wins; writes <dir>/pairs.csv)"""
import csv, json, math, re, sys, collections
from pathlib import Path
D = Path(sys.argv[1])
jobs = json.loads((D / 'manifest.json').read_text())['jobs']
expected = {j['name']: j for j in jobs}
kv = re.compile(r'(\w+)=(\S+)')
res = {}
ld = collections.defaultdict(list)     # job -> [landdrop rows]
for line in (D / 'out/batch.err').open(errors='replace'):
    if line.startswith('[duel] '):
        k = dict(kv.findall(line))
        if k.get('job') in expected:
            row = {'winner': k['winner'], 'round': int(k['round']), 'a_cpu': int(k['a_cpu_ms']), 'b_cpu': int(k['b_cpu_ms']),
                   'a_digest': k['a_digest']}
            assert k['job'] not in res or res[k['job']] == row, k['job']
            res[k['job']] = row
    elif line.startswith('[landdrop] '):
        k = dict(kv.findall(line))
        m = re.search(r' T(\d+) ', line)
        k['T'] = int(m.group(1))
        ld[k['job']].append(k)
missing = sorted(set(expected) - set(res))
print(f'coverage {len(res)}/{len(expected)}' + (f'  MISSING {len(missing)}: {missing[:8]}' if missing else ''))
arms = sorted({n.split('__')[0][3:] for n in expected})
deals = sorted({n.split('__', 1)[1] for n in expected})
def r(arm, deal): return res.get(f'LD_{arm}__{deal}')
out = []
for deal in deals:
    row = {'deal': deal}
    for a in arms:
        x = r(a, deal)
        row[f'{a}_win'] = '' if x is None else int(x['winner'] == 'A')
        row[f'{a}_round'] = '' if x is None else x['round']
        row[f'{a}_cpu_s'] = '' if x is None else round((x['a_cpu'] + x['b_cpu']) / 1000)
        row[f'{a}_digest'] = '' if x is None else x['a_digest']
    out.append(row)
with (D / 'pairs.csv').open('w', newline='') as f:
    w = csv.DictWriter(f, fieldnames=list(out[0])); w.writeheader(); w.writerows(out)
for a in arms:
    have = [d for d in deals if r(a, d)]
    wins = sum(r(a, d)['winner'] == 'A' for d in have)
    print(f'{a}: EE wins {wins}/{len(have)} ({100*wins/max(1,len(have)):.1f}%)')
for a in arms:
    if a == 'ctl': continue
    pairs = [d for d in deals if r(a, d) and r('ctl', d)]
    n = len(pairs)
    if n < 2: continue
    diff = [int(r(a, d)['winner'] == 'A') - int(r('ctl', d)['winner'] == 'A') for d in pairs]
    mean = sum(diff) / n
    se = math.sqrt(sum((x - mean) ** 2 for x in diff) / (n - 1) / n)
    cpu_a = sum(r(a, d)['a_cpu'] + r(a, d)['b_cpu'] for d in pairs)
    cpu_c = sum(r('ctl', d)['a_cpu'] + r('ctl', d)['b_cpu'] for d in pairs)
    ee_a = sum(r(a, d)['a_cpu'] for d in pairs); ee_c = sum(r('ctl', d)['a_cpu'] for d in pairs)
    same = sum(r(a, d)['a_digest'] == r('ctl', d)['a_digest'] for d in pairs)
    print(f'{a} vs ctl: n={n} delta={100*mean:+.2f}pp 95%CI=[{100*(mean-1.96*se):+.2f},{100*(mean+1.96*se):+.2f}]pp '
          f'flips to EE/opp={diff.count(1)}/{diff.count(-1)}; identical EE games {same}/{n}; '
          f'duel CPU {cpu_a/max(cpu_c,1):.3f}x, EE-side CPU {ee_a/max(ee_c,1):.3f}x')
    flips = [(d, r('ctl', d)['winner'], r('ctl', d)['round'], r(a, d)['winner'], r(a, d)['round']) for d, x in zip(pairs, diff) if x]
    for f_ in flips: print('   flip', f_)
    by = collections.defaultdict(lambda: [0, 0, 0])
    for d, x in zip(pairs, diff):
        o = d.split('__')[0]; by[o][0] += 1; by[o][1] += x == 1; by[o][2] += x == -1
    print('   per opponent (n, +EE, -EE): ' + ', '.join(f'{o} {v[0]}/{v[1]}/{v[2]}' for o, v in sorted(by.items())))
# Fire census: per arm, every real EE main-phase root.
print('\nCENSUS ([landdrop] rows at real EE main-phase roots; reason 0 n/a, 1 premise, 2 discard exc, 3 mana exc)')
for a in arms:
    rows = [x for n, v in ld.items() if n.startswith(f'LD_{a}__') for x in v]
    c = collections.Counter(int(x['reason']) for x in rows)
    fired = sum(1 for x in rows if x['p1'] == '1' or x['p2'] == '1')
    noland_r1 = sum(1 for x in rows if x['reason'] == '1' and x['land'] == '0')
    noline_r1 = sum(1 for x in rows if x['reason'] == '1' and x['line'] == '0')
    deals_fired = len({n for n, v in ld.items() if n.startswith(f'LD_{a}__') and any(x['reason'] == '1' for x in v)})
    deals_nolandr1 = sorted({n.split('__', 1)[1] for n, v in ld.items() if n.startswith(f'LD_{a}__')
                             and any(x['reason'] == '1' and x['land'] == '0' and x['line'] == '1' for x in v)})
    print(f'{a}: roots={len(rows)} reasons={dict(sorted(c.items()))} prune-fired={fired} '
          f'deals-with-premise={deals_fired} | premise roots whose chosen line plays NO land: {noland_r1} '
          f'(of which no searched line: {noline_r1}); deals with such a skip: {len(deals_nolandr1)}')
    by_t = collections.Counter(x['T'] for x in rows if x['reason'] == '1')
    print(f'   premise roots by turn: {dict(sorted(by_t.items()))}')
