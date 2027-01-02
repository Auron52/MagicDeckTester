#!/usr/bin/env python3
"""spd-prunecyc: scan duel replay traces (<job>_duel.json 'why' blocks) for root-menu sizes per decision.

Usage: opts_scan.py <trace dir> [--deck Cyclone|EE] [--dump N]
Prints, per deck side, the distribution of the max root 'opts' per decision (over worlds and passes), and dumps the
N largest decisions' shown root lines. Read-only.
"""
import json, os, re, sys, collections, statistics
OPTS = re.compile(r'(\d+)=d(\d+)/([\w-]+)/(\d+) opts')
def side_deck(job, side):
    parts = job.split('__')
    # AB__tag__A__B__nn or S11__A__B__nn
    if parts[0] == 'AB': a, b = parts[2], parts[3]
    else: a, b = parts[1], parts[2]
    return a if side == 'A' else b
def main():
    d = sys.argv[1]; deck = None; dump = 5
    if '--deck' in sys.argv: deck = sys.argv[sys.argv.index('--deck') + 1]
    if '--dump' in sys.argv: dump = int(sys.argv[sys.argv.index('--dump') + 1])
    rows = []
    for fn in sorted(os.listdir(d)):
        if not fn.endswith('_duel.json'): continue
        try: g = json.load(open(os.path.join(d, fn)))
        except Exception: continue
        job = g.get('job', fn)
        for s in g['steps']:
            w = s.get('why')
            if not w: continue
            actor = s.get('actor')
            dk = side_deck(job, actor)
            if deck and dk != deck: continue
            mx = 0; worlds = 0
            for line in w:
                if 'NC-K world' in line or 'full-line' in line: worlds += 1
                for m in OPTS.finditer(line): mx = max(mx, int(m.group(4)))
            rows.append((mx, worlds, job, s['seq'], s.get('turn'), s['kind'], dk, w))
    by = collections.defaultdict(list)
    for r in rows: by[r[6]].append(r[0])
    for dk, v in sorted(by.items()):
        v2 = sorted(v)
        q = lambda p: v2[min(len(v2) - 1, int(p * len(v2)))]
        print(f'{dk}: decisions={len(v)} opts p50={q(.5)} p90={q(.9)} p99={q(.99)} max={v2[-1]} sum={sum(v)} >100:{sum(1 for x in v if x>100)} >500:{sum(1 for x in v if x>500)}')
    rows.sort(key=lambda r: -r[0])
    for r in rows[:dump]:
        print('=' * 100); print(r[0], r[2], 'seq', r[3], 'T', r[4], r[5], r[6])
        shown = [l for l in r[7] if l.startswith('    ') and ('win T' in l or 'no better' in l or 'no win' in l)]
        for l in shown[:24]: print(l[:260])
main()
