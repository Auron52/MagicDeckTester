#!/usr/bin/env python3
"""For every pick in premerge-picks.log, list lines the NEW commit removes that the ORIGINAL did not remove,
and lines the ORIGINAL adds that the new commit does not add (per file, multiset). Flags lost content."""
import subprocess, sys, re, collections
W = sys.argv[1]; LOG = sys.argv[2]
def diff(rev):
    out = subprocess.run(['git', '-C', W, 'show', '--format=', '-U0', '--no-color', rev],
                         capture_output=True, text=True, errors='replace').stdout
    rem, add = collections.Counter(), collections.Counter()
    f = None
    for l in out.splitlines():
        if l.startswith('+++ '): f = l[6:]; continue
        if l.startswith('--- '): continue
        if l.startswith('-'): rem[(f, l[1:].strip())] += 1
        elif l.startswith('+'): add[(f, l[1:].strip())] += 1
    return rem, add
seen = {}
for line in open(LOG):
    m = re.match(r'^([0-9a-f]{7,40}) <- ([0-9a-f]{7,40})', line.strip())
    if not m: continue
    seen[m.group(2)] = m.group(1)   # later lines (rewrites) win
for orig, new in seen.items():
    ro, ao = diff(orig); rn, an = diff(new)
    extra_rem = [(k, c - ro.get(k, 0)) for k, c in rn.items() if c > ro.get(k, 0) and k[1] and not k[1].startswith('//')]
    missing_add = [(k, c - an.get(k, 0)) for k, c in ao.items() if c > an.get(k, 0) and k[1] and not k[1].startswith('//')]
    if len(extra_rem) + len(missing_add) >= int(sys.argv[3] if len(sys.argv) > 3 else 3):
        print(f'== {new} <- {orig}: extra-removed {len(extra_rem)}, missing-added {len(missing_add)}')
        for (f, t), c in (extra_rem[:4]):
            print(f'   -{f}: {t[:110]}')
        for (f, t), c in (missing_add[:4]):
            print(f'   +MISSING {f}: {t[:100]}')
