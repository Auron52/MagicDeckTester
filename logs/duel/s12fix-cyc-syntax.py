#!/usr/bin/env python3
"""-fsyntax-only check of the given source files (int13k-c tree) using ctl-int13k's Release compile_commands.
Paths into the ctl-int13k tree's src/ and test/ are rewritten to the int13k-c tree (the build's generated/ and _deps/
include dirs are only read). A file with no entry (a new unit test) borrows a unit test's entry as a template.
usage: syntax.py <compile_commands.json> <logdir> <jobs> <file>..."""
import json, shlex, subprocess, sys, os
from concurrent.futures import ThreadPoolExecutor

OLD = '/workspaces/MagicDeckTester/.claude/worktrees/ctl-int13k/'
NEW = '/workspaces/MagicDeckTester/.claude/worktrees/s12fix-cyc/'
TEMPLATE = NEW + 'test/unit/test_s11fix_vote.cpp'

cc, logdir, jobs = sys.argv[1], sys.argv[2], int(sys.argv[3])
files = [os.path.realpath(f) for f in sys.argv[4:]]
os.makedirs(logdir, exist_ok=True)
db = {}
for e in json.load(open(cc)):
    if 'CMAKE_INTDIR=\\"Release\\"' in e['command'] or 'CMAKE_INTDIR="Release"' in e['command']:
        f = os.path.realpath(e['file']).replace(OLD, NEW)
        db.setdefault(f, e)


def run(f):
    e = db.get(f)
    if e is None and '/test/unit/' in f:
        e = db.get(TEMPLATE)
    if e is None:
        return f, None, 'no compile command'
    args = shlex.split(e['command'])
    out = []
    skip = False
    for a in args:
        if skip:
            skip = False
            continue
        if a in ('-o', '-c'):
            skip = True
            continue
        if a.startswith('-O'):
            continue
        if a.startswith('-I' + OLD + 'src') or a.startswith('-I' + OLD + 'test'):
            a = a.replace(OLD, NEW)
        out.append(a)
    out += ['-fsyntax-only', f]
    p = subprocess.run(out, cwd=logdir, capture_output=True, text=True)
    name = f.replace(NEW, '').replace('/', '_')
    with open(os.path.join(logdir, name + '.log'), 'w') as fh:
        fh.write(' '.join(out) + '\n' + p.stderr)
    return f, p.returncode, p.stderr


bad = 0
with ThreadPoolExecutor(jobs) as ex:
    for f, rc, err in ex.map(run, files):
        errs = [l for l in (err or '').splitlines() if ' error: ' in l]
        print(f'{"OK " if rc == 0 else "ERR"} rc={rc} errors={len(errs)} {f}', flush=True)
        for l in errs[:15]:
            print('    ' + l, flush=True)
        if rc != 0:
            bad += 1
print(f'SYNTAX DONE bad={bad}', flush=True)
sys.exit(1 if bad else 0)
