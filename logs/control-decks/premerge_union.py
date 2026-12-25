#!/usr/bin/env python3
"""Resolve diff3 conflict hunks in a file by UNION (ours then theirs, base dropped).

usage: premerge_union.py <file> [--hunks 1,3] [--theirs-first] [--list]
Hunks are numbered from 1 in file order. Without --hunks every hunk is resolved.
--list prints each hunk's ours/base/theirs line counts and the first line of each side.
"""
import sys

def parse(lines):
    out, hunks, i = [], [], 0
    while i < len(lines):
        l = lines[i]
        if l.startswith('<<<<<<< '):
            ours, base, theirs = [], [], []
            i += 1
            cur = ours
            while not lines[i].startswith('>>>>>>> '):
                if lines[i].startswith('||||||| '):
                    cur = base
                elif lines[i].startswith('=======') and lines[i].rstrip('\n') == '=======':
                    cur = theirs
                else:
                    cur.append(lines[i])
                i += 1
            hunks.append((ours, base, theirs))
            out.append(len(hunks) - 1)
        else:
            out.append(l)
        i += 1
    return out, hunks

def main():
    a = sys.argv[1:]
    path = a[0]
    sel = None
    theirs_first = '--theirs-first' in a
    if '--hunks' in a:
        sel = {int(x) for x in a[a.index('--hunks') + 1].split(',')}
    lines = open(path, encoding='utf-8').readlines()
    out, hunks = parse(lines)
    if '--list' in a:
        for k, (o, b, t) in enumerate(hunks, 1):
            f = lambda s: (s[0].strip()[:70] if s else '')
            print(f'#{k}: ours={len(o)} base={len(b)} theirs={len(t)} | {f(o)} | {f(t)}')
        return
    res = []
    for item in out:
        if isinstance(item, int):
            k = item + 1
            o, b, t = hunks[item]
            if sel is None or k in sel:
                res.extend(t + o if theirs_first else o + t)
            else:
                res.append('<<<<<<< ours\n'); res.extend(o)
                res.append('||||||| base\n'); res.extend(b)
                res.append('=======\n'); res.extend(t)
                res.append('>>>>>>> theirs\n')
        else:
            res.append(item)
    open(path, 'w', encoding='utf-8').writelines(res)

main()
