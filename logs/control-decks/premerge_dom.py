#!/usr/bin/env python3
"""Resolve a Dominance.h sizeof(GameState/Player/...) static_assert conflict: keep ours (comment history + marker +
assert), insert theirs' NEW comment lines just before ours' PREMERGE marker line, keep the LARGER number, and append
`note` to the PREMERGE marker. usage: premerge_dom.py <file> <hunk> "<note>"  """
import sys, re
p, n, note = sys.argv[1], int(sys.argv[2]), sys.argv[3]
L = open(p).read().split('\n'); out = []; j = 0; k = 0
while j < len(L):
    if L[j].startswith('<<<<<<< '):
        k += 1; blk = []; j += 1
        while not L[j].startswith('>>>>>>> '): blk.append(L[j]); j += 1
        if k != n:
            out.append('<<<<<<< HEAD'); out.extend(blk); out.append(L[j]); j += 1; continue
        bi = next(i for i, x in enumerate(blk) if x.startswith('|||||||')); ei = blk.index('=======')
        ours, base, theirs = blk[:bi], blk[bi+1:ei], blk[ei+1:]
        tcom = [x for x in theirs if x.lstrip().startswith('//') and x not in base]
        oa = [i for i, x in enumerate(ours) if 'static_assert(sizeof(' in x][-1]
        ta = [x for x in theirs if 'static_assert(sizeof(' in x][-1]
        num = lambda s: int(re.search(r'==\s*(\d+)', s).group(1))
        big = max(num(ours[oa]), num(ta))
        assert_line = re.sub(r'==\s*\d+', '== %d' % big, ours[oa])
        mi = next((i for i, x in enumerate(ours) if 'PREMERGE: measure at first compile' in x), None)
        if mi is None:
            new = ours[:oa] + tcom + ['// PREMERGE: measure at first compile (%s; larger kept)' % note] + [assert_line] + ours[oa+1:]
        else:
            # marker may span lines up to the assert
            new = ours[:mi] + tcom + ['// PREMERGE: measure at first compile (%s; larger kept)' % note] + [assert_line] + ours[oa+1:]
        out.extend(new); j += 1; continue
    out.append(L[j]); j += 1
open(p, 'w').write('\n'.join(out))
