#!/usr/bin/env python3
"""Replace conflict hunk N (1-based, file order) of <file> with stdin text.
usage: premerge_set.py <file> <N> < replacement
Special replacement keywords (whole stdin): OURS, THEIRS, UNION, UNION-THEIRS-FIRST."""
import sys
path, n = sys.argv[1], int(sys.argv[2])
rep = sys.stdin.read()
lines = open(path, encoding='utf-8').readlines()
out, i, k = [], 0, 0
while i < len(lines):
    l = lines[i]
    if l.startswith('<<<<<<< '):
        k += 1
        j = i
        ours, base, theirs, cur = [], [], [], None
        cur = ours
        j += 1
        while not lines[j].startswith('>>>>>>> '):
            if lines[j].startswith('||||||| '):
                cur = base
            elif lines[j].rstrip('\n') == '=======':
                cur = theirs
            else:
                cur.append(lines[j])
            j += 1
        if k == n:
            key = rep.strip()
            if key == 'OURS': out.extend(ours)
            elif key == 'THEIRS': out.extend(theirs)
            elif key == 'UNION': out.extend(ours + theirs)
            elif key == 'UNION-THEIRS-FIRST': out.extend(theirs + ours)
            else:
                out.append(rep if rep.endswith('\n') else rep + '\n')
        else:
            out.extend(lines[i:j + 1])
        i = j + 1
        continue
    out.append(l)
    i += 1
if k < n:
    sys.exit(f'only {k} hunks')
open(path, 'w', encoding='utf-8').writelines(out)
