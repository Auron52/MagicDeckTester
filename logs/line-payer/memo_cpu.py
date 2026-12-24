#!/usr/bin/env python3
"""HookA verdict memo: per-deck batch CPU (the per-job cpu= of the batch stdout, ms) for memo on (mean of two arms), memo
off (mean of two arms) and the line payer off, run back to back. cut = share of the line payer's added CPU removed.
usage: memo_cpu.py PREFIX   (reads PREFIX.{on,on2,off,off2,lp0}.out)"""
import re, sys, collections
def cpu(f):
    c = collections.Counter()
    for l in open(f, errors="replace"):
        m = re.match(r"(\S+): played=\d+ avg=\S+ digest=\S+ ms=\d+ units=\d+ cpu=(\d+)", l)
        if m: c[re.sub(r"_s\d+$", "", m.group(1))] += int(m.group(2))
    return c
p = sys.argv[1]
A = {a: cpu("%s.%s.out" % (p, a)) for a in ("on", "on2", "off", "off2", "lp0")}
print("%-24s %8s %8s %8s %9s %9s %9s %6s %7s" % ("deck", "lp0", "off", "on", "off/lp0", "on/lp0", "on/off", "cut", "on~on2"))
T = collections.Counter()
for d in sorted(A["lp0"]):
    z = A["lp0"][d] / 1000; f = (A["off"][d] + A["off2"][d]) / 2000; n = (A["on"][d] + A["on2"][d]) / 2000
    T["z"] += z; T["f"] += f; T["n"] += n
    cut = (f - n) / (f - z) if f > z else float("nan")
    spread = (A["on"][d] - A["on2"][d]) / max(1, A["on2"][d])
    print("%-24s %8.1f %8.1f %8.1f %+8.1f%% %+8.1f%% %+8.1f%% %5.0f%% %+6.1f%%" % (d, z, f, n, 100 * (f / z - 1), 100 * (n / z - 1),
          100 * (n / f - 1), 100 * cut, 100 * spread))
z, f, n = T["z"], T["f"], T["n"]
print("%-24s %8.1f %8.1f %8.1f %+8.1f%% %+8.1f%% %+8.1f%% %5.0f%%" % ("ALL", z, f, n, 100 * (f / z - 1), 100 * (n / z - 1),
      100 * (n / f - 1), 100 * (f - n) / (f - z)))
for a in ("on", "on2", "off", "off2"): print("total %s = %.1f s" % (a, sum(A[a].values()) / 1000))
