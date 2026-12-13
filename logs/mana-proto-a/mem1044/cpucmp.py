#!/usr/bin/env python3
"""mem1044: per-job CPU of run B vs run A on their common jobs (batch.out cpu=, ms). usage: cpucmp.py <A> <B>"""
import re, sys
def j(d):
    o = {}
    for l in open(f'{d}/batch.out'):
        m = re.match(r'(\S+): .* ms=(\d+) units=\d+ cpu=(\d+)', l)
        if m: o[m.group(1)] = (int(m.group(2)), int(m.group(3)))
    return o
a, b = j(sys.argv[1]), j(sys.argv[2])
k = [x for x in a if x in b]
ca, cb = sum(a[x][1] for x in k), sum(b[x][1] for x in k)
print(f'jobs={len(k)} cpu_ms A={ca} B={cb} B/A={cb/ca:.3f}')
