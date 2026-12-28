#!/usr/bin/env python3
"""Heuristic first-pass split of DOMINATED-LAND flags (flags.jsonl rows) into mechanism buckets."""
import json, re, sys, collections

def parse_board(b):
    m = re.search(r'board=\[(.*?)\] hand=\[(.*?)\] float=(\S+)', b)
    if not m: return None
    perms = [x.strip() for x in m.group(1).split(', ') if x.strip()]
    hand = [x.strip() for x in m.group(2).split(', ') if x.strip()]
    return perms, hand, m.group(3)

def bucket(d):
    det = d['detail']
    m = re.search(r'by paying (.*?); the engine ended (.*)$', det)
    if not m: return 'unparsed'
    pay, eend = m.group(1), m.group(2)
    eb = parse_board(eend); rb = parse_board(d['board'])
    if not eb or not rb: return 'unparsed'
    eperms, ehand, efl = eb
    plan = d['plan']
    casts = re.findall(r'cast:([^+(@]+)', plan)
    casts = [c.strip() for c in casts]
    # cast card still in engine end hand more times than root hand minus casts
    rh = collections.Counter(rb[1]); eh = collections.Counter(ehand)
    cc = collections.Counter(casts)
    dropped = [c for c in cc if eh[c] > rh[c] - cc[c]]
    paynums = set(re.findall(r'#(\d+)', pay))
    enums = set(re.findall(r'#(\d+)', ' '.join(eperms)))
    gone = [n for n in paynums if n not in enums]
    digs = bool(re.search(r'dig:|Brainstorm|Ponder|Preordain|Opt\b|Consider|draw', plan))
    if dropped and efl != '-': return 'A:pretap-for-skipped-cast'
    if gone: return 'C:oracle-taps-leaving-permanent'
    if efl != '-' and digs: return 'B:float-across-draw'
    if efl != '-': return 'D:float-overpay'
    return 'E:no-float-other'

rows = []
for f in sys.argv[1:]:
    for l in open(f):
        d = json.loads(l)
        if d.get('cls') == 'DOMINATED-LAND': rows.append(d)
tot = collections.Counter(); per = collections.defaultdict(collections.Counter)
ex = collections.defaultdict(list)
for d in rows:
    b = bucket(d); tot[b] += 1; per[d['deck']][b] += 1
    if len(ex[(b, d['deck'])]) < 2: ex[(b, d['deck'])].append(d)
print(sum(tot.values()), dict(tot.most_common()))
for dk, v in sorted(per.items(), key=lambda x: -sum(x[1].values())): print(' ', dk, dict(v.most_common()))
if '--ex' in sys.argv[0:1]: pass
json.dump({'%s|%s' % k: v for k, v in ex.items()}, open('/workspaces/MagicDeckTester/build/scratch/payer-rank/examples.json', 'w'), indent=1)
