#!/usr/bin/env python3
"""Per-deck user CPU (s, summed from each job's cpu= ms) and work units for several arms of one manifest.
usage: cpu_table.py PREFIX [PREFIX...]   (PREFIX.out = an mtg --batch stdout; jobs named <deck>_s<seed>)"""
import re, sys, collections
arms = sys.argv[1:]
data = []
for a in arms:
    c, u = collections.Counter(), collections.Counter()
    for l in open(a + ".out", errors="replace"):
        m = re.match(r"(\S+): played=\d+ avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)", l)
        if m:
            d = re.sub(r"_s\d+$", "", m.group(1)); u[d] += int(m.group(2)); c[d] += int(m.group(3))
    data.append((c, u))
decks = sorted(set().union(*[set(c) for c, _ in data]))
print("| deck | " + " | ".join("CPU s %s" % a.rsplit("/", 1)[-1] for a in arms) + " | CPU vs first |")
print("|---|" + "---|" * (len(arms) + 1))
tot = [0] * len(arms)
for d in decks:
    row = [data[i][0][d] / 1000.0 for i in range(len(arms))]
    for i, v in enumerate(row): tot[i] += v
    print("| %s | %s | %s |" % (d, " | ".join("%.1f" % v for v in row),
          " / ".join("%+.1f%%" % (100.0 * (v / row[0] - 1)) if row[0] else "-" for v in row[1:])))
print("| **ALL** | %s | %s |" % (" | ".join("%.1f" % v for v in tot),
      " / ".join("%+.1f%%" % (100.0 * (v / tot[0] - 1)) for v in tot[1:])))
