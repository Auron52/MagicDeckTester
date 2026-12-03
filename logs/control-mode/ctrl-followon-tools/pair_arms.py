#!/usr/bin/env python3
"""Pair two arms of one pooled pass cell-for-cell: same unprefixed job name (deck__keyhash__cap) and gi.
usage: pair_arms.py <pass dir> <prefixA> <prefixB> [deck regex]
Per deck: cells paired, digest-identical share, kill round A vs B (unkilled = 16), and job-level cpu A vs B on
jobs whose gi sets are equal (cpu is only reported per job)."""
import json
import os
import re
import sys
from collections import defaultdict

JOB_RE = re.compile(r"^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)")
P, A, B = sys.argv[1:4]
rx = re.compile(sys.argv[4] if len(sys.argv) > 4 else ".")
res = {}
with open(os.path.join(P, "batch.out"), errors="replace") as f:
    for line in f:
        m = JOB_RE.match(line.strip())
        if m:
            res[m.group(1)] = int(m.group(7))


def wins(name):
    p = os.path.join(P, name + ".wins")
    out = {}
    if not os.path.exists(p) or name not in res:
        return None
    for line in open(p):
        s = line.split()
        if len(s) >= 3:
            out[int(s[0])] = (int(s[1]), s[2])
    return out


names = defaultdict(set)
for fn in os.listdir(P):
    if fn.endswith(".wins"):
        for pre in (A, B):
            if fn.startswith(pre):
                names[pre].add(fn[len(pre):-5])
common = sorted(n for n in names[A] & names[B] if rx.search(n))
agg = defaultdict(lambda: defaultdict(float))
for n in common:
    wa, wb = wins(A + n), wins(B + n)
    if wa is None or wb is None:
        continue
    d = n.split("__")[0]
    g = agg[d]
    for gi in set(wa) & set(wb):
        ta = wa[gi][0] if wa[gi][0] > 0 else 16
        tb = wb[gi][0] if wb[gi][0] > 0 else 16
        g["cells"] += 1
        g["same"] += wa[gi][1] == wb[gi][1]
        g["ka"] += ta
        g["kb"] += tb
        g["later"] += ta > tb
        g["earlier"] += ta < tb
    if set(wa) == set(wb):
        g["jobs_eq"] += 1
        g["cpu_a"] += res[A + n]
        g["cpu_b"] += res[B + n]
print("%-14s %6s %6s %7s %7s %6s %6s %6s %8s %8s %6s" % ("deck", "cells", "same%", "kA", "kB", "A>B", "A<B",
                                                         "jobsEq", "cpuA_h", "cpuB_h", "A/B"))
tot = defaultdict(float)
for d, g in sorted(agg.items(), key=lambda kv: -kv[1]["cpu_a"]):
    for k, v in g.items():
        tot[k] += v
    c = max(1, g["cells"])
    print("%-14s %6d %5.1f%% %7.2f %7.2f %6d %6d %6d %8.2f %8.2f %6s" % (
        d[:14], g["cells"], 100 * g["same"] / c, g["ka"] / c, g["kb"] / c, g["later"], g["earlier"], g["jobs_eq"],
        g["cpu_a"] / 3.6e6, g["cpu_b"] / 3.6e6, "%.2f" % (g["cpu_a"] / g["cpu_b"]) if g["cpu_b"] else "-"))
c = max(1, tot["cells"])
print("%-14s %6d %5.1f%% %7.2f %7.2f %6d %6d %6d %8.2f %8.2f %6s" % (
    "(all)", tot["cells"], 100 * tot["same"] / c, tot["ka"] / c, tot["kb"] / c, tot["later"], tot["earlier"],
    tot["jobs_eq"], tot["cpu_a"] / 3.6e6, tot["cpu_b"] / 3.6e6,
    "%.2f" % (tot["cpu_a"] / tot["cpu_b"]) if tot["cpu_b"] else "-"))
