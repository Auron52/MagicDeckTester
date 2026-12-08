# usage: fixcmp3.py <sparse_tag> [live_tag=fix2] -> E.8-style comparison + writes <sparse_tag>.rec.manifest.json
import json, math, re, sys
E8 = '/workspaces/MagicDeckTester/.claude/worktrees/maze-leaf/logs/vlq_maze_s_end/sparse'
V = E8 + '/variants/maze_s_end'
S = '/workspaces/MagicDeckTester/build/scratch/maze-sparse-rc'
st = sys.argv[1]; lt = sys.argv[2] if len(sys.argv) > 2 else 'fix2'
seeds = list(range(7705000, 7785000, 10000))
def wins(p): return {int(l.split()[0]): (int(l.split()[1]) if int(l.split()[1]) > 0 else 9, l.split()[2]) for l in open(p) if l.strip()}
def jl(p):
    d = {}
    for ln in open(p, errors='replace'):
        m = re.match(r'(\S+): played=(\d+) avg=([\d.]+) digest=(\w+) ms=(\d+) units=(\d+)', ln)
        if m: d[m.group(1)] = int(m.group(6))
    return d
JS, JL, JE = jl(f'{S}/{st}.log'), jl(f'{S}/{lt}.log'), jl(f'{E8}/sparse.log')
def cmp(name, A, B, ua, ub):
    diffs, ident, moved = [], 0, []
    for s in seeds:
        a, b = A(s), B(s)
        assert len(a) == 500 and len(b) == 500, (name, s, len(a), len(b))
        for gi in range(500):
            d = b[gi][0] - a[gi][0]; diffs.append(d); ident += a[gi][1] == b[gi][1]
            if d: moved.append((s, gi, a[gi][0], b[gi][0]))
    n = len(diffs); mean = sum(diffs) / n; sd = math.sqrt(sum((x - mean) ** 2 for x in diffs) / (n - 1))
    print(f'{name}: n={n} net={sum(diffs):+d} mean={mean:+.5f} t={mean/(sd/math.sqrt(n)) if sd else 0:+.2f} '
          f'earlier={sum(1 for x in diffs if x<0)} later={sum(1 for x in diffs if x>0)} ident={ident}/{n} units={ub/ua:.4f}x')
    return moved
L = lambda s: wins(f'{S}/{lt}.wins/f2-live_s{s}.wins'); SP = lambda s: wins(f'{S}/{st}.wins/f2-sparse_s{s}.wins')
EL = lambda s: wins(f'{E8}/sparse.wins/maze_s_end-live_s{s}.wins'); ES = lambda s: wins(f'{E8}/sparse.wins/maze_s_end-sparse_s{s}.wins')
u = lambda d, pre, arm: sum(d[f'{pre}-{arm}_s{s}'] for s in seeds)
mv = cmp(f'{st} sparse vs {lt} live (E.8 comparison)', L, SP, u(JL, 'f2', 'live'), u(JS, 'f2', 'sparse'))
for m in mv: print('   ', m, 'SLOWER' if m[3] > m[2] else '')
cmp(f'{lt} live vs E.8 live', EL, L, u(JE, 'maze_s_end', 'live'), u(JL, 'f2', 'live'))
cmp(f'{st} sparse vs E.8 sparse', ES, SP, u(JE, 'maze_s_end', 'sparse'), u(JS, 'f2', 'sparse'))
rec = [dict(name=f'rec-{st}_s{s}_gi{gi}', deck=f"{V}/sparse/Maze's End.cod", profile=f"{V}/sparse/Maze's End.profile.json",
            games=1, seed=s + gi, game_index=gi, depth=8, budget_ms=0, ignore_play_profile=True, abandon_units=2000000,
            max_turns=8) for (s, gi, a, b) in mv if b > a]
json.dump({'jobs': rec}, open(f'{S}/{st}.rec.manifest.json', 'w'), indent=1)
print('slower games -> recovery jobs:', [j['name'] for j in rec])
