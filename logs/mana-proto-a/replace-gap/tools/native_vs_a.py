#!/usr/bin/env python3
"""b3: native (O arm) play with the resource shadow at every 4th gate / consider call.
Each record holds native's FINAL verdict (`engine`: the site's answer and, on an admit, the engine's own apply of
the line) and A's verdict (`v`). Prints, per deck and site, the confusion of A against native, then the top
disagreeing lines. Also cross-references b2's A-refuses-applier-pays lines: for each refused card list, how often
native's gate also refused the same list in b3."""
import json, collections, re, sys
D = '/workspaces/MagicDeckTester/build/scratch/mana-proto-a/replace-gap'
conf = collections.Counter(); dis = collections.Counter(); seen = collections.defaultdict(collections.Counter)
for l in open(D + '/b3/batch.err', errors='replace'):
    if not l.startswith('[mana-shadow] ') or ('"site":"gate"' not in l and '"site":"consider"' not in l): continue
    try: j = json.loads(l[14:])
    except Exception: continue
    deck = j['job'].split('__')[1]
    v = j['v']; e = j['engine']
    conf[(deck, j['site'], e, j['site_says'], v, j['apply_drop'])] += 1
    steps = ', '.join(s.split('(')[0] for s in j['steps'].split('|')) if j['steps'] else ''
    seen[(deck, j['site'])][(steps, e, v)] += 1
    if v in ('payable', 'unpayable') and j['agree'] == 0:
        dis[(deck, j['site'], 'native pays, A refuses' if e else 'native refuses, A pays', j['steps'][:100], j['apply_drop'])] += 1
print('Native FINAL verdict = its site answer, its deferred check on an admit, then the engine apply of the line.')
print('| deck | site | records | both pay | both refuse | A refuses, native pays | A pays, native site/deferred check refuses | A pays, native admits, applier drops | A no verdict (native pays / refuses) |')
print('|---|---|---|---|---|---|---|---|---|')
decks = sorted({k[0] for k in conf})
for d in decks:
    for s in ('gate', 'consider'):
        c = {k: v for k, v in conf.items() if k[0] == d and k[1] == s}
        if not c: continue
        n = sum(c.values())
        F = lambda pred: sum(x for k, x in c.items() if pred(k[2], k[3], k[4], k[5]))
        V = ('payable', 'unpayable')
        both_pay = F(lambda e, ss, v, ad: e == 1 and v == 'payable')
        both_ref = F(lambda e, ss, v, ad: e == 0 and v == 'unpayable')
        ref_np = F(lambda e, ss, v, ad: e == 1 and v == 'unpayable')
        pay_nr = F(lambda e, ss, v, ad: e == 0 and v == 'payable' and not (ss == 1 and ad == 1))
        pay_drop = F(lambda e, ss, v, ad: e == 0 and v == 'payable' and ss == 1 and ad == 1)
        nv1 = F(lambda e, ss, v, ad: e == 1 and v not in V); nv0 = F(lambda e, ss, v, ad: e == 0 and v not in V)
        pc = lambda x: '%d (%.1f%%)' % (x, 100.0 * x / max(1, n))
        print('| %s | %s | %d | %s | %s | %s | %s | %s | %s / %s |' % (d, s, n, pc(both_pay), pc(both_ref), pc(ref_np), pc(pay_nr), pc(pay_drop), pc(nv1), pc(nv0)))
print()
print('Top disagreements (deck, site, kind, line, apply_drop):')
for k, v in dis.most_common(40): print(v, k)
# cross-reference b2 refusals
ref = collections.Counter()
for l in open(D + '/b2/batch.err', errors='replace'):
    if not l.startswith('[mana-play-audit] REFUSES'): continue
    m = re.match(r'\[mana-play-audit\] \S+ site=(\S+) job=R__(.+?)__\d+ .*? why=.*? \[(.*)\]$', l.strip())
    if m: ref[(m.group(2), m.group(1), m.group(3))] += 1
print()
print('b2 A-refuses-applier-pays lines (top 4 per deck) vs native verdict on the same list in b3 (sampled records):')
per = collections.defaultdict(list)
for k, v in ref.most_common(): per[k[0]].append((v, k))
for d, L in per.items():
    for v, k in L[:4]:
        nat = seen.get((d, k[1]), {})
        np_ = sum(x for (st, e, av), x in nat.items() if st == k[2] and e == 1)
        nr_ = sum(x for (st, e, av), x in nat.items() if st == k[2] and e == 0)
        ar_ = sum(x for (st, e, av), x in nat.items() if st == k[2] and av == 'unpayable')
        print('  %s %s [%s]: b2 refusals %d | b3 records: native pays %d, native refuses %d (A unpayable %d)' % (d, k[1], k[2][:80], v, np_, nr_, ar_))
