#!/usr/bin/env python3
"""WP-A paired A/B report (wp-a-findings.md section 8). Reads batch.err [duel] lines and trace/*_duel.json.
Per matchup per arm: EE (side A) wins, mean EE-win round, mean opp-win round, CPU (a+b) vs DEF; paired flips vs DEF
(winner differs) with the first round whose PLAYED action differs and the first round whose decision trace ('why')
differs; HX byte-identity on non-Merfolk deals (both side digests equal to DEF).
usage: compare.py [abdir] [--detail]"""
import json, math, re, sys
from pathlib import Path
A = Path(next((a for a in sys.argv[1:] if not a.startswith('--')),
              '/workspaces/MagicDeckTester/build/scratch/duel/review-set1/wpa/ab'))
DETAIL = '--detail' in sys.argv
OPPS = ('merfolk', 'stompy', 'cyclone', 'mburn')
rows = {}
for line in open(A / 'batch.err', errors='replace'):
    if line.startswith('[duel] '):
        m = dict(re.findall(r'(\w+)=(\S+)', line)); rows[m['job']] = m
def cpu(r): return int(r.get('a_cpu_ms', 0)) + int(r.get('b_cpu_ms', 0))
def ident(r, s): return r['a_digest'] == s['a_digest'] and r['b_digest'] == s['b_digest']
def steps(job):
    p = list((A / 'trace').glob(f'{job}_gi*_duel.json'))
    return json.load(open(p[0]))['steps'] if p else None
def norm(x, job): return str(x).replace(job, 'J')
def firstdiff(j1, j2):
    s1, s2 = steps(j1), steps(j2)
    if s1 is None or s2 is None: return ('?', '?', '')
    act = why = None; desc = ''
    for a, b in zip(s1, s2):
        ka = norm((a.get('round'), a.get('actor'), a.get('phase'), a.get('kind'), a.get('text', '')), j1)
        kb = norm((b.get('round'), b.get('actor'), b.get('phase'), b.get('kind'), b.get('text', '')), j2)
        if why is None and [norm(w, j1) for w in a.get('why') or []] != [norm(w, j2) for w in b.get('why') or []]:
            why = f"r{a.get('round')}{a.get('actor')}"
        if ka != kb:
            act = f"r{a.get('round')}{a.get('actor')}"; desc = f"{a.get('text', '')[:90]!r} vs {b.get('text', '')[:90]!r}"
            if why is None: why = act
            break
    if act is None and len(s1) != len(s2): act = f'len {len(s1)}/{len(s2)}'
    return (act or '=', why or '=', desc)
def ci(d):
    n = len(d); mu = sum(d) / n
    sd = math.sqrt(sum((x - mu) ** 2 for x in d) / (n - 1)) if n > 1 else 0.0
    return mu, 1.96 * sd / math.sqrt(n)
print(f'{len(rows)}/535 jobs reported')
for arm in ('M0', 'LH', 'HX'):
    print(f'\n== {arm} vs DEF ==')
    for opp in OPPS:
        ks = [(f'{arm}__{opp}__{i:02d}', f'DEF__{opp}__{i:02d}') for i in range(40)]
        ps = [(rows[x], rows[y], x, y) for x, y in ks if x in rows and y in rows]
        if not ps: continue
        n = len(ps)
        def stat(k):
            rs = [p[k] for p in ps]; w = [r for r in rs if r['winner'] == 'A']; l = [r for r in rs if r['winner'] != 'A']
            mr = sum(int(r['round']) for r in w) / max(1, len(w)); lr = sum(int(r['round']) for r in l) / max(1, len(l))
            return len(w), mr, len(l), lr, sum(cpu(r) for r in rs)
        wa, mra, la, lra, ca = stat(0); wd, mrd, ld, lrd, cd = stat(1)
        d = [(p[0]['winner'] == 'A') - (p[1]['winner'] == 'A') for p in ps]; mu, h = ci(d)
        same = sum(ident(p[0], p[1]) for p in ps)
        print(f'{opp:8s} n={n:2d}  EE wins {arm} {wa} (r{mra:.2f}) vs DEF {wd} (r{mrd:.2f})  delta {100*mu:+.1f}pp '
              f'[{100*(mu-h):+.1f},{100*(mu+h):+.1f}]  opp-win round {arm} {lra:.2f} / DEF {lrd:.2f}  '
              f'byte-identical {same}/{n}  CPU {arm} {ca/3.6e6:.1f} core-h vs DEF {cd/3.6e6:.1f} ({ca/max(1,cd):.2f}x)')
        for a, b, x, y in ps:
            flip = a['winner'] != b['winner']
            if flip or (DETAIL and not ident(a, b)):
                act, why, desc = firstdiff(x, y)
                tag = 'FLIP' if flip else 'diff'
                print(f'   {tag} {x}: {arm} {a["winner"]} r{a["round"]} ({a["a_life"]}/{a["b_life"]}) vs DEF {b["winner"]} '
                      f'r{b["round"]} ({b["a_life"]}/{b["b_life"]})  first play diff {act}, first why diff {why}  {desc}')
