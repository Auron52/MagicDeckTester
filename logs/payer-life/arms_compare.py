#!/usr/bin/env python3
"""Step-1c: compare every arm of a pooled multi-arm batch (make_arms_manifest.py) against its base arm, per deck:
mean loss-penalized win turn (unwon = 9), faster / slower games, net turns, work units and CPU.
usage: arms_compare.py PREFIX [--moved FILE]   (PREFIX.out / PREFIX.err)"""
import re, sys, collections
pre = sys.argv[1]
moved_file = sys.argv[sys.argv.index("--moved") + 1] if "--moved" in sys.argv else None
W = collections.defaultdict(dict)   # arm -> (deck, gi) -> turn
for l in open(pre + ".err", errors="replace"):
    m = re.search(r"\[win\] job=(\S+)__(\S+)_s\d+ gi=(\d+) wt=(-?\d+)", l)
    if m:
        wt = int(m.group(4)); W[m.group(2)][(m.group(1), int(m.group(3)))] = wt if wt > 0 else 9
J = collections.defaultdict(dict)   # arm -> deck -> (units, cpu)
for l in open(pre + ".out", errors="replace"):
    m = re.match(r"(\S+)__(\S+)_s\d+: played=(\d+) avg=\S+ digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)", l)
    if m:
        J[m.group(2)][m.group(1)] = (int(m.group(6)), int(m.group(7)), m.group(4))
moved = []
base = W["base"]
for arm in sorted(a for a in W if a != "base"):
    print("== arm %s vs base" % arm)
    print("%-24s %6s %8s %8s %6s %6s %5s %8s %8s %5s" % ("deck", "games", "base", "delta", "fast", "slow", "net", "units%", "cpu%", "digdf"))
    agg = collections.defaultdict(lambda: [0, 0.0, 0.0, 0, 0])
    for k, a in base.items():
        if k not in W[arm]: continue
        b = W[arm][k]; g = agg[k[0]]
        g[0] += 1; g[1] += a; g[2] += b
        if b < a: g[3] += 1
        elif b > a: g[4] += 1; moved.append((arm, k[0], k[1], a, b))
    T = [0, 0.0, 0.0, 0, 0, 0, 0, 0, 0]
    for dk in sorted(agg):
        g = agg[dk]
        u0, c0, d0 = J["base"].get(dk, (0, 0, "")); u1, c1, d1 = J[arm].get(dk, (0, 0, ""))
        for i in range(5): T[i] += g[i]
        T[5] += u0; T[6] += u1; T[7] += c0; T[8] += c1
        print("%-24s %6d %8.4f %+8.4f %6d %6d %+5d %+7.2f%% %+7.2f%% %5s" % (dk, g[0], g[1] / g[0], (g[2] - g[1]) / g[0], g[3], g[4],
              int(round(g[2] - g[1])), 100.0 * (u1 - u0) / max(1, u0), 100.0 * (c1 - c0) / max(1, c0), "y" if d0 != d1 else ""))
    print("%-24s %6d %8.4f %+8.4f %6d %6d %+5d %+7.2f%% %+7.2f%%" % ("ALL", T[0], T[1] / max(1, T[0]), (T[2] - T[1]) / max(1, T[0]),
          T[3], T[4], int(round(T[2] - T[1])), 100.0 * (T[6] - T[5]) / max(1, T[5]), 100.0 * (T[8] - T[7]) / max(1, T[7])))
if moved_file:
    with open(moved_file, "w") as f:
        for m in moved: f.write("%s\t%s\t%d\t%d\t%d\n" % m)
