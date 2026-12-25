#!/usr/bin/env python3
# perf script -F ip,sym --no-inline  ->  folded stacks (function names without argument lists)
import sys, re
from collections import Counter
c = Counter(); cur = []
def name(sym):
    sym = sym.replace('(anonymous namespace)', 'anon')
    # drop the trailing argument list (the last top-level parenthesised group) and clone suffixes
    sym = re.sub(r' \[clone [^\]]*\]', '', sym)
    depth = 0; cut = None
    for i, ch in enumerate(sym):
        if ch == '(':
            if depth == 0 and not sym.startswith('operator()', max(0, i - 8)): cut = i if cut is None else cut
            depth += 1
        elif ch == ')': depth -= 1
    if cut is not None and not sym.startswith('operator'): sym = sym[:cut]
    return sym
for line in sys.stdin:
    line = line.rstrip('\n')
    if not line.strip():
        if cur: c[';'.join(reversed(cur))] += 1
        cur = []; continue
    parts = line.strip().split(' ', 1)
    cur.append(name(parts[1]) if len(parts) > 1 else '?')
if cur: c[';'.join(reversed(cur))] += 1
for k, v in c.items(): print(f'{k} {v}')
