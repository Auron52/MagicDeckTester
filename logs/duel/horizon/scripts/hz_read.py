#!/usr/bin/env python3
"""Part 2 readout: per deal, the arms' winners on the predicted loser L; class = first arm (S2 < Fd < B4 < D8 < F8 < C)
where L does NOT lose; per-arm recovery counts per matchup and kind; Fd x B4 cross-table; Fdb balance; set 1 vs set 2;
the loser's first all-nw decision (every candidate scored nw on every sample) per arm.
Usage: hz_read.py batch.err picked.json [--md]"""
import re, sys, json, collections

err, picked = sys.argv[1], sys.argv[2]
ORDER = ["S2", "Fd", "B4", "D8", "F8", "C"]
ARMS = ["S", "S2", "Fd", "Fdb", "B4", "D8", "F8", "C"]
CLS = {"S2": "churn", "Fd": "(f) forecast length", "B4": "(a) budget", "D8": "(b) own depth", "F8": "(c) forecast @d8",
       "C": "(d) hidden info"}
P = {p["job"]: p for p in json.load(open(picked))}
res, seeds = {}, {}
cand = collections.defaultdict(lambda: collections.defaultdict(list))   # (job, seed) -> T -> [all-nw?]
for l in open(err, errors="replace"):
    m = re.match(r"\[duel\] job=HZ_(\w+?)__(set\d)__(\S+) gi=\d+ a_seed=(\d+) b_seed=(\d+) .* winner=(\S+) round=(\d+) "
                 r".*a_cpu_ms=(\d+) b_cpu_ms=(\d+)", l)
    if m:
        res[(m.group(1), m.group(3))] = dict(winner=m.group(6), round=int(m.group(7)), a_seed=m.group(4),
                                             b_seed=m.group(5), cpu=(int(m.group(8)) + int(m.group(9))) / 1e3)
        continue
    if l.startswith("[nc-k]   cand"):
        m = re.search(r"wt: (.*?) T(\d+) pick=\S+ job=HZ_(\w+?)__set\d__(\S+) seed=(\d+)", l)
        if m:
            ws = m.group(1).split()
            cand[(m.group(3), m.group(4), m.group(5))][int(m.group(2))].append(all(w == "nw" for w in ws))
def lost(arm, job):
    r = res.get((arm, job))
    if not r:
        return None
    L = P[job]["loser"].upper()
    return r["winner"] == ("B" if L == "A" else "A")
def first_allnw(arm, job):
    r = res.get((arm, job))
    if not r:
        return None
    seed = r["a_seed"] if P[job]["loser"] == "a" else r["b_seed"]
    ts = cand.get((arm, job, seed), {})
    allnw = sorted(t for t, v in ts.items() if v and all(v))
    own = sorted(ts)
    if not allnw:
        return ("never", len(own))
    return (allnw[0], sum(1 for t in own if t >= allnw[0]), len(own))
done = [j for j in P if all((a, j) in res for a in ARMS)]
print("deals with every arm finished: %d / %d; results: %d / %d jobs" % (len(done), len(P), len(res), 8 * len(P)))
# per deal table
rows = []
for j, p in sorted(P.items(), key=lambda kv: (kv[1]["set"], kv[1]["opp"], kv[1]["kind"], kv[0])):
    outs = []
    for a in ARMS:
        x = lost(a, j)
        outs.append("-" if x is None else ("L" if x else "w"))
    s_lost = lost("S", j)
    cls = ""
    if s_lost is False:
        cls = "S not lost"
    elif s_lost:
        for a in ORDER:
            if lost(a, j) is False:
                cls = CLS[a]
                break
        else:
            cls = "none" if all(lost(a, j) is not None for a in ORDER) else "pending"
    rows.append((p, j, outs, cls))
print("\n| set | opp | kind | deal | " + " | ".join(ARMS) + " | class (first non-loss in S2<Fd<B4<D8<F8<C) | L first all-nw T (own decisions from it / total), S |")
print("|---|---|---|---|" + "---|" * len(ARMS) + "---|---|")
for p, j, outs, cls in rows:
    fa = first_allnw("S", j)
    print("| %s | %s | %s | %s | %s | %s | %s |" % (p["set"], p["opp"], p["kind"], j, " | ".join(outs), cls,
          "-" if fa is None else ("never (%d)" % fa[1] if fa[0] == "never" else "T%d (%d/%d)" % fa)))
# counts
print("\nPer-arm non-loss counts among deals whose S arm LOST (each arm on its own):")
grp = collections.defaultdict(list)
for p, j, outs, cls in rows:
    if lost("S", j):
        grp[(p["opp"], p["kind"])].append(j)
        grp[("ALL", p["kind"])].append(j)
print("| opp | kind | S lost | " + " | ".join(ORDER + ["Fdb"]) + " |")
print("|---|---|---|" + "---|" * (len(ORDER) + 1))
for k in sorted(grp):
    js = grp[k]
    cells = []
    for a in ORDER + ["Fdb"]:
        v = [lost(a, j) for j in js if lost(a, j) is not None]
        cells.append("%d/%d" % (sum(1 for x in v if x is False), len(v)))
    print("| %s | %s | %d | %s |" % (k[0], k[1], len(js), " | ".join(cells)))
print("\nClass counts (first non-loss in order):")
cc = collections.Counter((p["set"], cls) for p, j, outs, cls in rows)
for k in sorted(cc):
    print("  %s %s: %d" % (k[0], k[1], cc[k]))
# Fd x B4
x = collections.Counter()
for p, j, outs, cls in rows:
    if lost("S", j) and lost("Fd", j) is not None and lost("B4", j) is not None:
        x[(not lost("Fd", j), not lost("B4", j))] += 1
print("\nFd x B4 among S losses (Fd recovers, B4 recovers): %s" % dict(x))
# Fdb balance: EE wins per opp, S vs Fdb
print("\nFdb vs S: EE (side A) wins per opponent, all 52 deals:")
for opp in sorted(set(p["opp"] for p in P.values())):
    js = [j for j, p in P.items() if p["opp"] == opp]
    for a in ("S", "Fd", "Fdb"):
        v = [res[(a, j)]["winner"] for j in js if (a, j) in res]
        print("  %s %s: EE %d / %d" % (opp, a, v.count("A"), len(v)), end="")
    print()
