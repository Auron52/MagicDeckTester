#!/usr/bin/env python3
"""Attack-release A/B comparison: per deck, games, base mean win turn (unwon = 9), rel - base delta with its paired se,
faster / slower counts, units% and cpu%; the slower games to MOVED. usage: attack_pay_compare.py PREFIX [--moved FILE] [--arms BASE REL]"""
import re, sys, collections, math
pre = sys.argv[1]
moved_file = sys.argv[sys.argv.index("--moved") + 1] if "--moved" in sys.argv else None
W = collections.defaultdict(dict)
for l in open(pre + ".err", errors="replace"):
    m = re.search(r"\[win\] job=(\S+)__(\S+)_s(\d+) gi=(\d+) wt=(-?\d+)", l)
    if m:
        wt = int(m.group(5)); W[m.group(2)][(m.group(1), int(m.group(4)), int(m.group(3)))] = wt if wt > 0 else 9
J = collections.defaultdict(dict)
for l in open(pre + ".out", errors="replace"):
    m = re.match(r"(\S+)__(\S+)_s\d+: played=(\d+) avg=\S+ digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)", l)
    if m:
        J[m.group(2)][m.group(1)] = (int(m.group(6)), int(m.group(7)), m.group(4))
A0, A1 = (sys.argv[sys.argv.index("--arms") + 1], sys.argv[sys.argv.index("--arms") + 2]) if "--arms" in sys.argv else ("base", "rel")
base, rel = W[A0], W[A1]
agg = collections.defaultdict(list)
moved = []
for k, a in base.items():
    if k in rel:
        agg[k[0]].append((a, rel[k]))
        if rel[k] > a: moved.append((k[0], k[1], k[2], a, rel[k]))
print("| deck | games | base | delta | se | faster | slower | net | units% | cpu% | digest |")
print("|---|---|---|---|---|---|---|---|---|---|---|")
T = []; U0 = U1 = C0 = C1 = 0
for dk in sorted(agg):
    v = agg[dk]; n = len(v); d = [b - a for a, b in v]; T += v
    mean = sum(d) / n; se = math.sqrt(sum((x - mean) ** 2 for x in d) / (n - 1) / n) if n > 1 else 0.0
    u0, c0, g0 = J[A0].get(dk, (0, 0, "")); u1, c1, g1 = J[A1].get(dk, (0, 0, ""))
    U0 += u0; U1 += u1; C0 += c0; C1 += c1
    print("| %s | %d | %.4f | %+.4f | %.4f | %d | %d | %+d | %+.2f%% | %+.2f%% | %s |" % (dk, n, sum(a for a, _ in v) / n, mean, se,
          sum(1 for x in d if x < 0), sum(1 for x in d if x > 0), int(round(sum(d))), 100.0 * (u1 - u0) / max(1, u0),
          100.0 * (c1 - c0) / max(1, c0), "same" if g0 == g1 else "moved"))
n = len(T); d = [b - a for a, b in T]; mean = sum(d) / max(1, n)
se = math.sqrt(sum((x - mean) ** 2 for x in d) / (n - 1) / n) if n > 1 else 0.0
print("| ALL | %d | %.4f | %+.4f | %.4f | %d | %d | %+d | %+.2f%% | %+.2f%% | |" % (n, sum(a for a, _ in T) / max(1, n), mean, se,
      sum(1 for x in d if x < 0), sum(1 for x in d if x > 0), int(round(sum(d))), 100.0 * (U1 - U0) / max(1, U0),
      100.0 * (C1 - C0) / max(1, C0)))
if moved_file:
    with open(moved_file, "w") as f:
        for m in moved: f.write("%s\t%d\t%d\t%d\t%d\n" % m)
