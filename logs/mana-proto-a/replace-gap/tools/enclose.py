#!/usr/bin/env python3
"""enclose.py file line -> the enclosing brace blocks (start line, end line, header)."""
import re, sys
sys.argv_ = sys.argv
src = open(sys.argv[1], encoding='utf-8', errors='replace').read()
target = int(sys.argv[2])
# reuse the stripper from funcs.py
exec(open(__file__.replace('enclose.py', 'strip.py')).read())
s = strip(src)
stack = []; line = 1; last = 0; blocks = []
for idx, ch in enumerate(s):
    if ch == '\n': line += 1; continue
    if ch == '{': stack.append((line, ' '.join(s[last:idx].split())[-140:])); last = idx + 1
    elif ch == '}':
        st, h = stack.pop(); last = idx + 1
        if st <= target <= line: blocks.append((st, line, h))
    elif ch == ';': last = idx + 1
for b in sorted(blocks): print('%d\t%d\t%d\t%s' % (b[0], b[1], b[1]-b[0]+1, b[2]))
