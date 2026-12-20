#!/usr/bin/env python3
"""b2 cause census: no-verdict reasons from the 1/256 resource shadow, and the audit trace lines
(A refuses / applier pays; A pays / applier drops) grouped by deck and card list."""
import json, re, collections
D = '/workspaces/MagicDeckTester/build/scratch/mana-proto-a/replace-gap'
nv = collections.Counter(); verd = collections.Counter()
ref = collections.Counter(); drop = collections.Counter(); refg = collections.defaultdict(set)
for l in open(D + '/b2/batch.err', errors='replace'):
    if l.startswith('[mana-shadow] '):
        try: j = json.loads(l[14:])
        except Exception: continue
        d = j['job'].split('__')[1]; verd[(d, j['site'], j['v'])] += 1
        if j['v'] not in ('payable', 'unpayable'): nv[(d, j['site'], j['v'], j['why'])] += 1
    elif l.startswith('[mana-play-audit] '):
        m = re.match(r'\[mana-play-audit\] (\S+) site=(\S+) job=R__(.+?)__\d+ gi=\d+ seed=(\d+) T(\d+) m\d fail_step=-?\d+ why=(.*?) \[(.*)\]$', l.strip())
        if not m: continue
        kind, site, d, seed, t, why, cards = m.groups()
        if kind.startswith('REFUSES'): ref[(d, site, cards[:100])] += 1; refg[(d, site, cards[:100])].add(seed)
        else: drop[(d, site, re.sub(r'\d+', 'N', why)[:90])] += 1
print('== shadow verdicts (1/256 per site), per deck / site / verdict')
for k, v in sorted(verd.items()): print(v, k)
print('\n== no-verdict reasons')
for k, v in nv.most_common(): print(v, k)
print('\n== A refuses, applier pays: top card lists per deck (count, distinct games)')
per = collections.defaultdict(list)
for k, v in ref.most_common(): per[k[0]].append((v, len(refg[k]), k[1], k[2]))
for d, L in per.items():
    for x in L[:6]: print(d, x)
print('\n== A pays, applier drops: top dropped cards per deck')
per = collections.defaultdict(list)
for k, v in drop.most_common(): per[k[0]].append((v, k[1], k[2]))
for d, L in per.items():
    for x in L[:5]: print(d, x)
