#!/usr/bin/env python3
"""Aggregate SLOW-GAME lines from v4 pass batch.err files: per deck count, total s, top games."""
import glob, re, sys, collections
V = "/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_v4"
rx = re.compile(r"SLOW-GAME (\d+)ms\s+job=(\S+) gi=(\d+) wt=(-?\d+) units=(\d+)")
agg = collections.defaultdict(list)
for f in sorted(glob.glob(V + "/pass*/batch.err")):
    p = f.split("/")[-2]
    for line in open(f, errors="replace"):
        m = rx.search(line)
        if not m: continue
        ms, job, gi, wt, u = m.groups()
        deck = job.split("__")[1] if job.startswith("XA__") else job.split("__")[0]
        agg[deck].append((int(ms), p, job, int(gi), int(wt), int(u)))
want = sys.argv[1:] 
for d, L in sorted(agg.items(), key=lambda kv: -sum(x[0] for x in kv[1])):
    L.sort(reverse=True)
    print("%-22s n=%5d  sum=%8.0f s  max=%7.0f s  med_ms_per_unit=%.3f" % (d, len(L), sum(x[0] for x in L)/1000, L[0][0]/1000, sorted(x[0]/max(1,x[5]) for x in L)[len(L)//2]))
    if d in want:
        for x in L[:8]: print("    ", x)
