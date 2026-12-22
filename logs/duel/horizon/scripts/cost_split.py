#!/usr/bin/env python3
"""Per side, per matchup: where a duel side's CPU goes ([duel] a_cpu_ms/b_cpu_ms and the [duel-cost] split).
Usage: cost_split.py batch.err manifest.json [...pairs]"""
import re, sys, json, os, collections, statistics

args = sys.argv[1:]
acc = collections.defaultdict(lambda: collections.defaultdict(list))
for i in range(0, len(args), 2):
    err, man = args[i], args[i + 1]
    jobs = {j["name"]: j for j in json.load(open(man))["jobs"]}
    tot = {}
    for l in open(err, errors="replace"):
        m = re.match(r"\[duel\] job=(\S+) gi=(\d+) .* winner=(\S+) round=(\d+) .* a_cpu_ms=(\d+) b_cpu_ms=(\d+)", l)
        if m:
            tot[(m.group(1), m.group(2), "A")] = (int(m.group(5)), int(m.group(4)))
            tot[(m.group(1), m.group(2), "B")] = (int(m.group(6)), int(m.group(4)))
            continue
        m = re.match(r"\[duel-cost\] job=(\S+) gi=(\d+) side=(\w) setup_cpu_ms=(\d+) fresh=(\d+)/(\d+)/(\d+) .*blk=(\d+)/(\d+)/(\d+) .*dev=(\d+)/(\d+)/(\d+) .*xc=(\d+)/(\d+)/(\d+) .*gd=\d+/\d+/\d+/\d+/(\d+)", l)
        if not m:
            continue
        job, gi, side = m.group(1), m.group(2), m.group(3)
        if job not in jobs or (job, gi, side) not in tot:
            continue
        j = jobs[job]
        a = os.path.basename(os.path.dirname(j["deck"])); b = os.path.basename(os.path.dirname(j["duel"]["deck"]))
        me, opp = (a, b) if side == "A" else (b, a)
        cpu, rnd = tot[(job, gi, side)]
        k = (me, opp)
        acc[k]["cpu"].append(cpu / 1000)
        acc[k]["setup"].append(int(m.group(4)) / 1000)
        acc[k]["fresh"].append(int(m.group(7)) / 1000)
        acc[k]["blk"].append(int(m.group(10)) / 1000)
        acc[k]["dev"].append(int(m.group(12)) / 1000)
        acc[k]["xc"].append(int(m.group(16)) / 1000)
        acc[k]["rounds"].append(rnd)
        acc[k]["fresh_n"].append(int(m.group(5)))
print("| side vs opp | games | side CPU-s/game mean (median) | mulligan | own-turn search | forecasts (dev) | blocks | xc | other | rounds | fresh turns |")
print("|---|---|---|---|---|---|---|---|---|---|---|")
for k in sorted(acc, key=lambda k: -statistics.mean(acc[k]["cpu"])):
    d = acc[k]
    c = statistics.mean(d["cpu"])
    parts = [statistics.mean(d[x]) for x in ("setup", "fresh", "dev", "blk", "xc")]
    other = c - sum(parts)
    print("| %s vs %s | %d | %.0f (%.0f) | %s | %.0f%% | %.1f | %.1f |" % (
        k[0], k[1], len(d["cpu"]), c, statistics.median(d["cpu"]),
        " | ".join("%.0f%%" % (100 * p / c) for p in parts), 100 * other / c,
        statistics.mean(d["rounds"]), statistics.mean(d["fresh_n"])))
