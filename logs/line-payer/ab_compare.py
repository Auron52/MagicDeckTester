#!/usr/bin/env python3
"""Step-1b A/B: per deck, mean loss-penalized win turn (unwon = 9), faster/slower games, work units and CPU, for each
ON arm against the OFF arm. Inputs are the batch's stdout (per-job units/cpu lines) and stderr (MTG_DUMP_WINS [win]
lines). Jobs are named <deck>_s<seed>; blocks of one deck are pooled.
usage: ab_compare.py OFF_PREFIX ON_PREFIX [ON_PREFIX...]   (PREFIX.out / PREFIX.err)  [--moved FILE]"""
import re, sys, collections
def wins(err):
    w = {}
    for l in open(err, errors="replace"):
        m = re.search(r"\[win\] job=(\S+) gi=(\d+) wt=(-?\d+)", l)
        if m:
            wt = int(m.group(3))
            w[(m.group(1), int(m.group(2)))] = wt if wt > 0 else 9
    return w
def jobs(out):
    j = {}
    for l in open(out, errors="replace"):
        m = re.match(r"(\S+): played=(\d+) avg=\S+ digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)", l)
        if m:
            j[m.group(1)] = (int(m.group(5)), int(m.group(6)), m.group(3))
    return j
def deck(job): return re.sub(r"_s\d+$", "", job)
args = [a for a in sys.argv[1:] if not a.startswith("--")]
moved_file = None
if "--moved" in sys.argv: moved_file = sys.argv[sys.argv.index("--moved") + 1]; args.remove(moved_file)
off = args[0]
W0, J0 = wins(off + ".err"), jobs(off + ".out")
moved = []
for on in args[1:]:
    W1, J1 = wins(on + ".err"), jobs(on + ".out")
    print("== %s vs %s" % (on, off))
    agg = collections.defaultdict(lambda: [0, 0.0, 0.0, 0, 0, 0, 0, 0, 0, 0])
    for k, a in W0.items():
        if k not in W1: continue
        b = W1[k]; d = deck(k[0]); g = agg[d]
        g[0] += 1; g[1] += a; g[2] += b
        if b < a: g[3] += 1
        elif b > a: g[4] += 1; moved.append((on, k[0], k[1], a, b))
        if b != a and on == args[1]: pass
    for j, (u, c, dg) in J0.items():
        if j in J1:
            g = agg[deck(j)]; g[5] += u; g[6] += J1[j][0]; g[7] += c; g[8] += J1[j][1]; g[9] += (dg != J1[j][2])
    print("%-24s %6s %8s %8s %8s %6s %6s %8s %8s %6s" % ("deck", "games", "off", "on", "delta", "fast", "slow", "units%", "cpu%", "digdf"))
    T = [0, 0.0, 0.0, 0, 0, 0, 0, 0, 0, 0]
    for d in sorted(agg):
        g = agg[d]
        if g[0] == 0: continue
        for i in range(10): T[i] += g[i]
        print("%-24s %6d %8.4f %8.4f %+8.4f %6d %6d %+7.2f%% %+7.2f%% %6d" % (d, g[0], g[1] / g[0], g[2] / g[0], (g[2] - g[1]) / g[0],
              g[3], g[4], 100.0 * (g[6] - g[5]) / max(1, g[5]), 100.0 * (g[8] - g[7]) / max(1, g[7]), g[9]))
    print("%-24s %6d %8.4f %8.4f %+8.4f %6d %6d %+7.2f%% %+7.2f%%" % ("ALL", T[0], T[1] / max(1, T[0]), T[2] / max(1, T[0]),
          (T[2] - T[1]) / max(1, T[0]), T[3], T[4], 100.0 * (T[6] - T[5]) / max(1, T[5]), 100.0 * (T[8] - T[7]) / max(1, T[7])))
if moved_file:
    with open(moved_file, "w") as f:
        for m in moved: f.write("%s\t%s\t%d\t%d\t%d\n" % m)
