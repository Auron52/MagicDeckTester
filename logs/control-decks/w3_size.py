#!/usr/bin/env python3
"""Resolve a diff3 sizeof-assert conflict hunk: keep OURS' comment history, append THEIRS' new comment lines, then
a `// PREMERGE-W3-SIZE: ...` marker line and OURS' static_assert line with the number replaced.

usage: w3_size.py <file> <hunk#> <new-number> "<marker note>"
Hunk numbering as premerge_union.py --list (1-based, file order). Other hunks are left untouched.
"""
import re, sys

path, hunk_no, num, note = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
lines = open(path, encoding='utf-8').read().split('\n')
out, i, h = [], 0, 0
while i < len(lines):
    l = lines[i]
    if not l.startswith('<<<<<<< '):
        out.append(l); i += 1; continue
    h += 1
    ours, base, theirs, cur = [], [], [], None
    start = i
    i += 1; cur = ours
    while not lines[i].startswith('>>>>>>> '):
        if lines[i].startswith('||||||| '):
            cur = base
        elif lines[i] == '=======':
            cur = theirs
        else:
            cur.append(lines[i])
        i += 1
    end = i; i += 1
    if h != hunk_no:
        out.extend(lines[start:end + 1]); continue
    sa = re.compile(r'static_assert\(sizeof\(')
    o_assert = [x for x in ours if sa.search(x)]
    if len(o_assert) != 1:
        sys.exit(f'hunk {h}: ours has {len(o_assert)} static_assert lines')
    base_set = set(base)
    t_new = [x for x in theirs if not sa.search(x) and x not in base_set and x not in ours]
    o_rest = [x for x in ours if not sa.search(x) and "PREMERGE-W3-SIZE" not in x]
    o_line = re.sub(r'(static_assert\(sizeof\(\w+\)\s*==\s*)\d+', r'\g<1>' + num, o_assert[0])
    indent = re.match(r'\s*', o_line).group(0)
    out.extend(o_rest + t_new + [f'{indent}// PREMERGE-W3-SIZE: {note}', o_line])
open(path, 'w', encoding='utf-8').write('\n'.join(out))
print(f'resolved hunk {hunk_no} of {h} -> {num}')
