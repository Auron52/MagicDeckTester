#!/usr/bin/env python3
"""Aggregate MTG_ORACLE_PAY_PROBES_TRACE lines (payprobes.py <stderr file>): tables, verify probes, options, DFS nodes,
fed / surplus extensions and pre-tap memo hits, per bill, largest first."""
import re, sys, collections
R = re.compile(r'\[pay-probes\] cost=(\S+) probes=(\d+) out=(\d+) capped=(\d) lazy=(\d) srcs=(\d+) dfs=(-?\d+) fed=(-?\d+) surplus=(-?\d+) memo_hits=(\d+) pre_hits=(\d+)')
agg = collections.defaultdict(lambda: [0] * 8); tot = [0] * 8
for l in open(sys.argv[1], errors='replace'):
    m = R.match(l)
    if not m: continue
    v = [1] + [int(m.group(i)) for i in (2, 3, 7, 8, 9, 10, 11)]
    for i in range(8): agg[m.group(1)][i] += v[i]; tot[i] += v[i]
print('tables %d probes %d out %d dfs %d fed %d surplus %d memo %d pre %d' % tuple(tot))
for k, a in sorted(agg.items(), key=lambda x: -x[1][1])[:10]:
    print('%-14s tables=%8d probes=%10d out=%9d dfs=%10d fed=%7d surplus=%9d memo=%7d pre=%9d' % (k, *a))
