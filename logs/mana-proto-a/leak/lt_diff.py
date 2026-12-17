#!/usr/bin/env python3
"""Diff two MTG_AUG_LEAK_TRACE streams (one game each): first base event that differs, with context."""
import sys

def load(path):
    ev = []
    for i, ln in enumerate(open(path, errors='replace')):
        if ln.startswith('[lt] '):
            ev.append((i + 1, ln.rstrip('\n')))
    return ev

def base(ev):
    return [(n, l) for n, l in ev if l.split()[1] in ('c', 'p', 'n') and ' aug=1 ' not in l]

a, b = load(sys.argv[1]), load(sys.argv[2])
ctx = int(sys.argv[3]) if len(sys.argv) > 3 else 12
ba, bb = base(a), base(b)
print('events', len(a), len(b), 'base', len(ba), len(bb))
for i in range(min(len(ba), len(bb))):
    if ba[i][1] != bb[i][1]:
        print('first diff at base event', i)
        print('--- A context'); [print(' ', x[0], x[1]) for x in ba[max(0, i - ctx):i + 3]]
        # B raw context including open/close/refuse
        lo = bb[max(0, i - ctx)][0]; hi = bb[i][0]
        print('--- B raw context (incl. allowance events)')
        for n, l in b:
            if lo <= n <= hi + 40: print(' ', n, l)
            if n > hi + 40: break
        break
else:
    print('no diff in common prefix')
