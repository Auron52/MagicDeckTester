#!/usr/bin/env python3
"""Offline estimate of how often MTG_NCK_CYCLER_CONSERVE would fire, from duel traces (read only).
For every Cyclone-side cycle of Street Wraith / Curator with no Unpredictable Cyclone on the battlefield, find the NC-K
vote that played it (the nearest earlier step of the same actor and round whose `why` holds "NC-K vote over"), take the
PLAYED candidate, build its hold-twin key by deleting the ' + 5:<cycler>...' token(s) (a bare 'land=' becomes '<pass>'),
and report whether a twin candidate exists, its worlds won vs the pick's, and whether the pick is consistently better
(better in >= 2 worlds, worse in none) -- i.e. whether the rule would yield. String-level approximation of RootKey.
usage: conserve_rate.py <trace_dir>..."""
import json, sys, glob, os, re, collections

CYC = ("Street Wraith", "Curator of Mysteries")
cand_re = re.compile(r'^\s+cand (\d+) \{(.*)\} per-world win: (.*?)(\s+<= PLAYED)?$')


def parse_vals(txt):
    out = []
    for tok in txt.split():
        if tok.startswith('T') and tok[1:].isdigit():
            out.append(int(tok[1:]))
        elif tok in ('nw', '-', '.', 'x'):
            out.append(None if tok == '.' else 99)
    return out


def twin_keys(key):
    ks = set()
    toks = key.split(' + ')
    idx = [i for i, t in enumerate(toks) if re.match(r'5:(Street Wraith|Curator of Mysteries)', t)]
    for m in range(1, 1 << len(idx)):
        keep = [t for j, t in enumerate(toks) if not (j in idx and (m >> idx.index(j)) & 1)]
        k = ' + '.join(keep)
        if k.strip() in ('land=', 'land=(defer)'):
            k = '<pass>'
        ks.add(k.strip())
    return ks


res = collections.Counter()
rows = []
for d in sys.argv[1:]:
    for f in sorted(glob.glob(os.path.join(d, '*_duel.json'))):
        job = os.path.basename(f).rsplit('_gi', 1)[0]
        if 'Cyclone' not in job or job.startswith('AB__') and not job.startswith('AB__ctl__'):
            continue   # AB arms replay the control's deals: count the control arm only
        g = json.load(open(f))
        t = job.split('__')
        A = t[2] if t[0] == 'AB' else t[1]
        side = 'A' if A == 'Cyclone' else 'B'
        steps = g['steps']
        for i, s in enumerate(steps):
            a = s.get('action') or {}
            if s.get('kind') != 'DISCARD' or s.get('actor') != side or a.get('cardName') not in CYC:
                continue
            bf = [c.get('cardName') for c in ((s.get('boards') or {}).get(side) or {}).get('battlefield', [])]
            if 'Unpredictable Cyclone' in bf:
                continue
            res['cycles_no_cyclone'] += 1
            vote = None
            for j in range(i, max(-1, i - 40), -1):
                w = steps[j].get('why') or []
                if steps[j].get('round') != s.get('round'):
                    break
                vl = [x for x in w if 'NC-K vote over' in x]
                if vl:
                    vote = w[w.index(vl[-1]):]
                    break
            if vote is None:
                res['no_vote_found (all worlds agreed / window)'] += 1
                continue
            cands = []
            for x in vote[1:]:
                m = cand_re.match(x)
                if m:
                    cands.append((m.group(2), parse_vals(m.group(3)), bool(m.group(4))))
            played = [c for c in cands if c[2]]
            if not played or not any(('5:' + n) in played[0][0] for n in CYC):
                res['played candidate is not the cycle (re-solve / window)'] += 1
                continue
            pk, pv, _ = played[0]
            tk = twin_keys(pk)
            tw = [c for c in cands if c[0].strip() in tk]
            if not tw:
                res['no hold twin among candidates'] += 1
                rows.append((job, s['round'], s['seq'], pk, 'no twin'))
                continue
            kmax = 15
            pw = sum(1 for v in pv if v is not None and v <= kmax)
            best = None
            for c in tw:
                if any(v is None for v in c[1]):
                    continue
                cw = sum(1 for v in c[1] if v <= kmax)
                if cw != pw:
                    continue
                ib = sum(1 for a_, b_ in zip(pv, c[1]) if a_ <= kmax and (b_ > kmax or a_ < b_))
                cb = sum(1 for a_, b_ in zip(pv, c[1]) if b_ <= kmax and (a_ > kmax or b_ < a_))
                if ib >= 2 and cb == 0:
                    res['twin equal wins but pick consistently better (keeps cycle)'] += 1
                    best = 'consistent'
                    break
                best = c
            if best is None:
                res['twin has fewer/more wins or absent cells'] += 1
                rows.append((job, s['round'], s['seq'], pk, 'twin not tied'))
            elif best != 'consistent':
                res['WOULD YIELD to hold twin'] += 1
                rows.append((job, s['round'], s['seq'], pk, 'YIELD -> ' + best[0]))
print(dict(res))
for r in rows:
    print('  ', r)
