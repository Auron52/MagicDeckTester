# Paired per-game comparison of batch .wins files. Usage: cmp_arms.py LOGDIR REF_JOB JOB [JOB ...]
# Unwon (-1) reads as 9 (max_turns 8 + 1). Prints avg, unwon, and per-job paired deltas vs REF.
import sys, os
d, ref, jobs = sys.argv[1], sys.argv[2], sys.argv[3:]
def load(j):
    out = {}
    p = os.path.join(d, j + '.wins')
    if not os.path.exists(p): return out
    for line in open(p):
        f = line.split()
        if len(f) >= 2: out[int(f[0])] = (9 if int(f[1]) < 0 else int(f[1]))
    return out
R = load(ref)
def stats(W):
    v = list(W.values()); return (sum(v) / len(v) if v else float('nan'), sum(1 for x in v if x == 9), len(v))
a, u, n = stats(R); print('%-16s avg=%.3f unwon=%d n=%d' % (ref, a, u, n))
for j in jobs:
    W = load(j); a, u, n = stats(W)
    common = sorted(set(W) & set(R))
    dl = [W[g] - R[g] for g in common]
    slower = [(g, W[g], R[g]) for g in common if W[g] > R[g]]
    faster = [(g, W[g], R[g]) for g in common if W[g] < R[g]]
    md = sum(dl) / len(dl) if dl else float('nan')
    print('%-16s avg=%.3f unwon=%d n=%d | vs %s paired=%d mean_delta=%+.3f slower=%d faster=%d' % (
        j, a, u, n, ref, len(common), md, len(slower), len(faster)))
    if '-v' in os.environ.get('CMPV', ''):
        print('   slower', slower); print('   faster', faster)
