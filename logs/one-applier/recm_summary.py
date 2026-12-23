#!/usr/bin/env python3
"""One-applier step 3 item 2: record-carrying committed searched phases in a lever-OFF census.

usage: recm_summary.py <census jsonl> [--examples N]

For each first-entry searched phase whose plan carries recorded continuations (rec > 0): does the census copy's
apply (ApplyPlanLive, the recording world) re-make the committed records (recm eq / keq / ne), and is the copy
census-equal to the executor (fingerprint, full state, digest log)?
"""
import json
import sys
from collections import Counter, defaultdict

nex = int(sys.argv[sys.argv.index('--examples') + 1]) if '--examples' in sys.argv else 5
c = Counter()
bydeck = defaultdict(Counter)
ex = defaultdict(list)
for line in open(sys.argv[1]):
    try:
        r = json.loads(line)
    except ValueError:
        continue
    if r.get('depth', 0) <= 0 or r.get('rec', 0) <= 0 or r.get('status') != 'done':
        continue
    recm = r.get('recm', '-')
    rk = recm if recm in ('eq', 'keq', '-') else 'ne'
    eq = r.get('equal') == 1 or r.get('both_won') == 1
    st = 'equal' if eq and r.get('full_eq', 1) == 1 and r.get('dlog_eq', 1) == 1 else \
         ('log' if eq and r.get('full_eq', 1) == 1 else ('hidden' if eq else 'DIFF'))
    k = (r.get('one', '-').split('+')[0], rk, st)
    c[k] += 1
    bydeck[r.get('job', '-').split('_')[0]][k] += 1
    if st != 'equal' and len(ex[k]) < nex:
        ex[k].append(r)
print('== record phases (depth > 0): verdict, recm, census ==')
for k, n in sorted(c.items(), key=lambda x: -x[1]):
    print('%6d  %-10s %-4s %s' % (n, k[0], k[1], k[2]))
print('\n== examples ==')
for k, rs in ex.items():
    print(k)
    for r in rs:
        print('   %s gi=%s T%s %s plan: %s' % (r.get('job'), r.get('gi'), r.get('turn'), r.get('phase'), r.get('plan', '')[:200]))
        if r.get('recm', '').startswith('ne:'):
            print('      recm: %s' % r['recm'][:400])
        for d in r.get('diffs', [])[:3]:
            print('      %s: exec+[%s] apply+[%s]' % (d['f'], d['exec_only'][:110], d['apply_only'][:110]))
        if r.get('dlog_eq', 1) == 0 and not r.get('diffs'):
            print('      log exec : %s' % r.get('log_exec', '')[:300])
            print('      log apply: %s' % r.get('log_apply', '')[:300])
