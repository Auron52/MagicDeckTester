#!/usr/bin/env python3
"""Name-level static reachability: which functions in the native mana files become unreferenced if the given
line regions (the gate / consider mana chains A would answer) are deleted.
usage: deletable.py <src_root> <region spec file:start-end>...
Nodes = top-level function definitions in TARGETS (overloads merged by unqualified name).
Roots = every identifier referenced in src outside node bodies and outside removed regions (other files, headers,
namespace-scope code), plus each node body's identifiers minus removed regions are edges.
Prints the unreachable nodes with line counts."""
import os, re, sys, collections
sys.path.insert(0, os.path.dirname(__file__))
from strip import strip
root = sys.argv[1]
regions = collections.defaultdict(list)
for spec in sys.argv[2:]:
    f, r = spec.rsplit(':', 1); a, b = map(int, r.split('-')); regions[f].append((a, b))
TARGETS = ['src/ai/ManaPayment.cpp', 'src/ai/ManaOracle.cpp', 'src/ai/TurnSolver.cpp']
ID = re.compile(r'[A-Za-z_]\w*')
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
                if m and m.group(1).split('::')[-1] not in ('if', 'for', 'while', 'switch', 'return', 'catch'):
                    kind = 'fn'; name = m.group(1)
            stack.append((kind, line, name)); last = idx + 1
        elif ch == '}':
            if stack:
                k, st, nm = stack.pop()
                if k == 'fn' and not any(x[0] == 'fn' for x in stack): res.append((st, line, nm))
            last = idx + 1
        elif ch == ';': last = idx + 1
    return res
def in_regions(f, ln): return any(a <= ln <= b for a, b in regions.get(f, []))
nodes = collections.defaultdict(lambda: {'lines': 0, 'defs': [], 'refs': set()})
root_refs = set()
removed_refs = set()
for dp, dn, fn in os.walk(os.path.join(root, 'src')):
    for x in fn:
        if not x.endswith(('.cpp', '.h', '.hpp', '.inc')): continue
        p = os.path.join(dp, x); rel = os.path.relpath(p, root)
        s = strip(open(p, encoding='utf-8', errors='replace').read())
        lines = s.split('\n')
        owner = [None] * (len(lines) + 2)
        for st, en, nm in funcs(s):
            key = nm.split('::')[-1]
            if rel in TARGETS and not (key.startswith('~') or key.startswith('operator')):
                nodes[key]['defs'].append((rel, st, en))
                nodes[key]['lines'] += en - st + 1
            else:
                key = '<ROOTFN>'
            for ln in range(st, en + 1): owner[ln] = key
        for i, t in enumerate(lines, 1):
            ids = set(ID.findall(t))
            if in_regions(rel, i): removed_refs |= ids; continue
            if owner[i] is None: continue   # namespace-scope declarations / struct members: not a use
            if owner[i] == '<ROOTFN>': root_refs |= ids
            else: nodes[owner[i]]['refs'] |= ids
for k, v in nodes.items(): v['refs'].discard(k)
reach = set(); parent = {}
from collections import deque
todo = deque()
for k in nodes:
    if k in root_refs: parent[k] = '<ROOT>'; todo.append(k)
while todo:
    k = todo.popleft()
    if k in reach: continue
    reach.add(k)
    for r in nodes[k]['refs']:
        if r in nodes and r not in parent: parent[r] = k; todo.append(r)
import os as _os
for q in _os.environ.get('WHY', '').split(','):
    if not q: continue
    path = [q]
    while path[-1] in parent and parent[path[-1]] != '<ROOT>' and len(path) < 30: path.append(parent[path[-1]])
    print('# why', q, '<-', ' <- '.join(path[1:]), '<- ROOT' if q in parent else 'UNREACHED')
dead = sorted((k for k in nodes if k not in reach), key=lambda k: -nodes[k]['lines'])
tot = collections.Counter()
for k in dead:
    for f, a, b in nodes[k]['defs']: tot[f] += b - a + 1
print('# unreachable after removal:', len(dead), 'functions;', dict(tot))
for k in dead:
    v = nodes[k]; d = '; '.join('%s:%d-%d' % (os.path.basename(f), a, b) for f, a, b in v['defs'])
    print('%6d  %-45s %s  %s' % (v['lines'], k, 'REMOVED-REGION-REF' if k in removed_refs else 'already-dead', d))
