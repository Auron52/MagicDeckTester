#!/usr/bin/env python3
"""callers.py <root> <name>... : for each name, the enclosing top-level function of every reference in src (excluding regions)."""
import os, re, sys, collections
sys.path.insert(0, os.path.dirname(__file__))
from strip import strip
import importlib.util
root = sys.argv[1]; names = sys.argv[2:]
EXCL = {'src/ai/TurnSolver.cpp': [(96383, 97873), (70671, 71224)]}
spec = importlib.util.spec_from_file_location('d', os.path.join(os.path.dirname(__file__), 'funcdefs.py'))
def funcs(s):
    stack = []; line = 1; last = 0; res = []
    for idx, ch in enumerate(s):
        if ch == '\n': line += 1; continue
        if ch == '{':
            h = ' '.join(s[last:idx].split()); kind = 'other'; name = ''
            in_fn = any(k == 'fn' for k, _, _ in stack)
            if not in_fn and re.search(r'\bnamespace\b', h) and '(' not in h: kind = 'ns'
            elif not in_fn and not re.search(r'\b(struct|class|union|enum)\b[^()]*$', h) and ')' in h and not h.endswith('='):
                m = re.search(r'([~\w:]+)\s*(?:<[^()]*>)?\s*\(', h)
                if m: kind = 'fn'; name = m.group(1)
            stack.append((kind, line, name)); last = idx + 1
        elif ch == '}':
            if stack:
                k, st, nm = stack.pop()
                if k == 'fn' and not any(x[0] == 'fn' for x in stack): res.append((st, line, nm))
            last = idx + 1
        elif ch == ';': last = idx + 1
    return res
out = {n: collections.Counter() for n in names}
for dp, dn, fn in os.walk(os.path.join(root, 'src')):
    for x in fn:
        if not x.endswith(('.cpp', '.h')): continue
        p = os.path.join(dp, x); rel = os.path.relpath(p, root)
        s = strip(open(p, encoding='utf-8', errors='replace').read()); lines = s.split('\n')
        fs = funcs(s)
        own = {}
        for st, en, nm in fs:
            for ln in range(st, en + 1): own[ln] = nm
        for i, t in enumerate(lines, 1):
            if any(a <= i <= b for a, b in EXCL.get(rel, [])): continue
            for n in names:
                if re.search(r'\b%s\b' % n, t):
                    out[n][(os.path.basename(rel), own.get(i, '<decl/ns>'))] += 1
for n in names:
    print('==', n)
    for (f, fn_), c in sorted(out[n].items(), key=lambda kv: -kv[1]):
        if fn_ == '<decl/ns>': continue
        print('   %3d  %s  %s' % (c, f, fn_))
