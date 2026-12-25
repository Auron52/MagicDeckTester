#!/usr/bin/env python3
"""Resolve a diff3 conflict hunk whose sides are each ONE line holding a bracketed, comma-separated list (a JS/Python
array such as SUBDECISIONS): keep OURS' line and append, before its closing bracket, every THEIRS token that neither
OURS nor BASE has (theirs' order).

usage: w3_listunion.py <file> <hunk#>
"""
import re, sys

path, hunk_no = sys.argv[1], int(sys.argv[2])
lines = open(path, encoding='utf-8').read().split('\n')
out, i, h = [], 0, 0
def toks(line):
    m = re.search(r'\[(.*)\]', line)
    return [t.strip() for t in m.group(1).split(',') if t.strip()] if m else []
while i < len(lines):
    l = lines[i]
    if not l.startswith('<<<<<<< '):
        out.append(l); i += 1; continue
    h += 1
    ours, base, theirs, cur = [], [], [], None
    start = i; i += 1; cur = ours
    while not lines[i].startswith('>>>>>>> '):
        if lines[i].startswith('||||||| '): cur = base
        elif lines[i] == '=======': cur = theirs
        else: cur.append(lines[i])
        i += 1
    end = i; i += 1
    if h != hunk_no:
        out.extend(lines[start:end + 1]); continue
    if len(ours) != 1 or len(theirs) != 1:
        sys.exit(f'hunk {h}: not one line per side ({len(ours)}/{len(theirs)})')
    o, t = toks(ours[0]), toks(theirs[0])
    b = toks(base[0]) if base else []
    add = [x for x in t if x not in o and x not in b]
    k = ours[0].rfind(']')
    out.append(ours[0][:k] + ''.join(',' + x for x in add) + ours[0][k:])
    print(f'hunk {h}: +{add}')
open(path, 'w', encoding='utf-8').write('\n'.join(out))
