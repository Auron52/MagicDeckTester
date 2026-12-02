#!/usr/bin/env python3
"""Cycle-weighted inclusive (children) diff of two perf --children reports. usage: perf_diff.py A.children.txt B.children.txt [N]"""
import re, sys
def ld(f):
    tot = None; d = {}
    for l in open(f):
        m = re.search(r'Event count \(approx.\): (\d+)', l)
        if m: tot = int(m.group(1)); continue
        m = re.match(r'\s+([\d.]+)%\s+([\d.]+)%\s+\[.\] (.*)', l)
        if m: d[m.group(3).strip()[:130]] = (float(m.group(1)), float(m.group(2)))
    return tot, d
ta, a = ld(sys.argv[1]); tb, b = ld(sys.argv[2]); n = int(sys.argv[3]) if len(sys.argv) > 3 else 40
diff = ta - tb
print(f"Gcycles A={ta/1e9:.1f} B={tb/1e9:.1f} diff={diff/1e9:.1f}")
rows = []
for s in set(a) | set(b):
    if s.startswith('0x'): continue
    ca = a.get(s, (0, 0))[0] * ta / 100; cb = b.get(s, (0, 0))[0] * tb / 100
    sa = a.get(s, (0, 0))[1] * ta / 100; sb = b.get(s, (0, 0))[1] * tb / 100
    rows.append((ca - cb, sa - sb, s))
rows.sort(reverse=True)
for c, sd, s in rows[:n]: print(f"{100*c/diff:7.1f}% {100*sd/diff:6.1f}%  {s[:110]}")
