# Analyse traj.py output: per real pre-combat decision, the search's committed win turn (P) vs the game's
# realised win turn (R) and an optional reference per-game win turn (REF .wins file, e.g. d8 b0).
# Usage: traj_an.py OUTDIR TAG [REF_WINS]
import sys, os, re, glob, collections
out, tag = sys.argv[1], sys.argv[2]
ref = {}
if len(sys.argv) > 3:
    for line in open(sys.argv[3]):
        f = line.split(); ref[int(f[0])] = 9 if int(f[1]) < 0 else int(f[1])
rows = []
for fn in glob.glob(os.path.join(out, tag + '_gi*.err')):
    gi = int(re.search(r'_gi(\d+)\.err', fn).group(1))
    txt = open(fn).read()
    m = re.search(r'avg \(turns\)\s*:\s*([0-9.]+)', txt)
    R = int(float(m.group(1))) if m else None
    for line in txt.splitlines():
        if not line.startswith('[traj]'): continue
        t = int(re.search(r' turn=(\d+)', line).group(1))
        P = int(re.search(r'committed_win=(-?\d+)', line).group(1))
        sd = int(re.search(r'sub_depth=(-?\d+)', line).group(1))
        plan = line.split('| plan=')[-1].strip()
        rows.append((gi, t, P, sd, R, ref.get(gi), plan))
rows.sort()
print('decisions', len(rows), 'games', len(set(r[0] for r in rows)))
# classify by whether P lies inside the committing pass's horizon (exact) or beyond (leaf value)
C = collections.Counter(); byturn = collections.defaultdict(collections.Counter)
for gi, t, P, sd, R, F, plan in rows:
    if R is None: continue
    truth = R if os.environ.get("TA_TRUTH","R") == "R" or F is None else min(R, F)
    inwin = P <= 8 and P - t <= sd
    if inwin: cls = 'inwindow'
    elif P > 8:
        cls = 'nowin_but_won' if truth <= 8 else 'nowin_and_unwon'
    else:
        d = P - truth
        cls = 'leaf_exact' if d == 0 else ('leaf_off1' if d == 1 else ('leaf_off2+' if d >= 2 else 'leaf_optimistic'))
    C[cls] += 1; byturn[t][cls] += 1
print(dict(C))
for t in sorted(byturn): print(' T%d' % t, dict(byturn[t]))
if '-v' in os.environ.get('TAV', ''):
    for r in rows: print(r[:6], r[6][:120])
