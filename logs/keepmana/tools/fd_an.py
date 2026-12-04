# Leaf-fidelity analysis of traj.py runs made with MTG_FD_TRACE=1 (the shipped full-depth path).
# Every "[fd] T<t> line win=<W> searched_depth=<sd> verified=<v>" is one real decision's committed value.
# W inside the searched horizon (W <= t+sd-1) is exact; beyond it, W is the d0 playout's value of the
# committed line's leaf (a no-win reads > max_turns). Compared with R (this game's realised win turn, a
# line that is reachable from the decision's position -> LOWER BOUND on the leaf error) and with F (the
# d8 b0 reference game's win turn from turn 1 -- an upper bound once the game has diverged).
# Usage: fd_an.py OUTDIR TAG REF_WINS [-v]
import sys, os, re, glob, collections
out, tag, refp = sys.argv[1], sys.argv[2], sys.argv[3]
verbose = '-v' in sys.argv
ref = {}
for line in open(refp):
    f = line.split(); ref[int(f[0])] = 9 if int(f[1]) < 0 else int(f[1])
rows = []
for fn in glob.glob(os.path.join(out, tag + '_gi*.err')):
    gi = int(re.search(r'_gi(\d+)\.err', fn).group(1))
    txt = open(fn).read()
    m = re.search(r'avg \(turns\)\s*:\s*([0-9.]+)', txt)
    if not m: continue
    R = int(float(m.group(1)))
    for mm in re.finditer(r'\[fd\] T(\d+) line win=(-?\d+) searched_depth=(\d+) verified=(\d)', txt):
        t, W, sd, v = map(int, mm.groups())
        rows.append((gi, t, 9 if (W > 8 or W < 0) else W, sd, v, R, ref.get(gi)))
rows.sort()
def cls_of(W, t, sd, truth):
    if W <= 8 and W <= t + sd - 1: return 'in_window'
    if W > 8: return 'leaf_nowin|truth_unwon' if truth > 8 else 'leaf_nowin|win_exists'
    d = W - truth
    return 'leaf_exact' if d == 0 else ('leaf_late1' if d == 1 else ('leaf_late2+' if d >= 2 else 'leaf_EARLY(opt)'))
for which in ('R', 'F'):
    C = collections.Counter(); byt = collections.defaultdict(collections.Counter)
    for gi, t, W, sd, v, R, F in rows:
        truth = R if which == 'R' else min(R, F)
        c = cls_of(W, t, sd, truth); C[c] += 1; byt[t][c] += 1
    print('vs %s (%s): decisions=%d' % (which, 'realised, lower bound' if which == 'R' else 'min(realised, d8b0), upper bound', len(rows)))
    print('  ', dict(sorted(C.items())))
    for t in sorted(byt): print('   T%d' % t, dict(sorted(byt[t].items())))
sdc = collections.Counter((t, sd) for gi, t, W, sd, v, R, F in rows)
print('searched_depth by turn:', dict(sorted(sdc.items())))
if verbose:
    for r in rows: print(r)
