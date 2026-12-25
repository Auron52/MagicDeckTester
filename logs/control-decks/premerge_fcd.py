#!/usr/bin/env python3
"""Resolve conflicts in src/duel/FcDiagMembers.inc (generated X-macro member lists): per #define line, keep OURS and
insert every token THEIRS added over BASE right after its predecessor in theirs (or at the end)."""
import re, sys

path = sys.argv[1]
lines = open(path, encoding='utf-8').read().split('\n')
out, j = [], 0

def by_macro(block):
    d = {}
    for l in block:
        m = re.match(r'#define (\w+)\(X\) (.*)$', l)
        if m:
            d[m.group(1)] = re.findall(r'X\((\w+)\)', m.group(2))
    return d

while j < len(lines):
    if lines[j].startswith('<<<<<<< '):
        blk = []
        j += 1
        while not lines[j].startswith('>>>>>>> '):
            blk.append(lines[j]); j += 1
        bi = next(i for i, x in enumerate(blk) if x.startswith('|||||||'))
        ei = blk.index('=======')
        ours, base, theirs = by_macro(blk[:bi]), by_macro(blk[bi + 1:ei]), by_macro(blk[ei + 1:])
        order = [m for m in re.findall(r'#define (\w+)\(X\)', '\n'.join(blk[:bi]))]
        for mac in order:
            o, b, t = list(ours[mac]), set(base.get(mac, [])), theirs.get(mac, [])
            for k, tok in enumerate(t):
                if tok in b or tok in o:
                    continue
                prev = next((t[i] for i in range(k - 1, -1, -1) if t[i] in o), None)
                o.insert(o.index(prev) + 1 if prev else len(o), tok)
            out.append('#define %s(X) %s' % (mac, ' '.join('X(%s)' % x for x in o)))
        j += 1
        continue
    out.append(lines[j]); j += 1
open(path, 'w', encoding='utf-8').write('\n'.join(out))
