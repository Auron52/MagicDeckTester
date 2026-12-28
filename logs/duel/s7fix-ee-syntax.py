import json, shlex, subprocess, sys, os
cc = json.load(open('/workspaces/MagicDeckTester/.claude/worktrees/ctl-int11/build/compile_commands.json'))
wt = '/workspaces/MagicDeckTester/.claude/worktrees/s7fix-ee'
src = '/workspaces/MagicDeckTester/.claude/worktrees/ctl-int11'
def entry(name):
    for e in cc:
        if e['file'].endswith(name): return e
    return None
targets = sys.argv[1:]
rc = 0
for t in targets:
    tmpl = t if entry(t) else 'test/unit/test_s7fix_burn.cpp'
    e = entry(tmpl)
    args = shlex.split(e['command']) if 'command' in e else e['arguments']
    out = []
    skip = False
    for a in args:
        if skip: skip = False; continue
        if a in ('-o', '-MF', '-MT', '-MQ'): skip = True; continue
        if a in ('-c', '-MD', '-MMD'): continue
        if a.startswith('-include') and 'cmake_pch' in a: continue
        if a.endswith(tmpl) or a == e['file']: continue
        out.append(a if '/build/' in a else a.replace(src, wt))
    # drop PCH include pairs
    cleaned = []
    i = 0
    while i < len(out):
        if out[i] == '-include' and i + 1 < len(out) and 'cmake_pch' in out[i+1]: i += 2; continue
        if out[i] in ('-Winvalid-pch',): i += 1; continue
        cleaned.append(out[i]); i += 1
    cmd = cleaned + ['-fsyntax-only', os.path.join(wt, t)]
    r = subprocess.run(cmd, cwd=e['directory'], capture_output=True, text=True)
    print(t, 'rc=', r.returncode, flush=True)
    if r.returncode != 0:
        rc = 1
        print(r.stderr[-6000:])
sys.exit(rc)
