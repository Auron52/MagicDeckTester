#!/usr/bin/env python3
"""Keyword-audit census analysis: run_v4_{A,B} (frozen v4 binary + v4 cards.json) vs run_new_{A,B} (the audit build +
its cards.json), one pooled manifest. Adapted from build/scratch/ctrl-doubleblock/census/analyze.py.
Writes census.json + census.txt into the census dir."""
import json, math, os, subprocess, sys
from collections import defaultdict, Counter

W = "/workspaces/MagicDeckTester/.claude/worktrees/ctrl-keyword-audit"
C = "/workspaces/MagicDeckTester/.claude/worktrees/control-mode"
D = "/workspaces/MagicDeckTester/build/scratch/ctrl-keyword-audit/census"
sys.path.insert(0, os.path.join(W, "scripts"))
import control_gauntlet as cg  # noqa: E402
import control_score as cs  # noqa: E402

SCHED = os.path.join(C, "logs/control-mode/schedule/v4/Enchanted_Evening.bodies.json")
BASE = os.path.join(C, "logs/control-mode/baseline40-v4")
DECKS = "auras,bruna,alchemist,elves,minotaur,gods,beasts,pd,kittyv3,colossus,knights,whiteknights,snow"
SEEDS = "6"
UNWON = 16
H = 12
FIXED = {"Shriekmaw", "Dimir House Guard", "Cid, Freeflier Pilot", "Deathbellow Raider", "Golgari Grave-Troll",
         "Ezuri, Renegade Leader", "Krosan Warchief", "Taunting Elf", "Knight Exemplar", "Iroas, God of Victory",
         "Stinkweed Imp", "Ice-Fang Coatl"}
out_lines = []


def p(*a):
    s = " ".join(str(x) for x in a)
    out_lines.append(s)
    print(s)


def mse(xs):
    n = len(xs)
    if n == 0:
        return float("nan"), float("nan")
    m = sum(xs) / n
    if n < 2:
        return m, float("nan")
    return m, math.sqrt(sum((x - m) ** 2 for x in xs) / (n - 1) / n)


def load(tag):
    inj, wins = defaultdict(list), {}
    for half in ("A", "B"):
        d = os.path.join(D, "run_%s_%s" % (tag, half))
        with open(os.path.join(d, "batch.err"), errors="replace") as f:
            _g, i, _p = cg.parse_stderr(f.read().splitlines())
        for k, v in i.items():
            inj[k] += v
        for fn in os.listdir(d):
            if fn.endswith(".wins"):
                wins[fn[:-5]] = cg.read_wins(os.path.join(d, fn))
    return inj, wins


meta = json.load(open(os.path.join(D, "cells/meta.json")))["jobs"]
inj, wins = {}, {}
for tag in ("v4", "new"):
    inj[tag], wins[tag] = load(tag)

# ---- goldfish identity ----------------------------------------------------------------------------------------------
gf_n = gf_same = 0
gf_diff = []
for job in sorted(set(wins["v4"]) | set(wins["new"])):
    if not (job.startswith("GF__") or job.startswith("GI__")):
        continue
    a, b = wins["v4"].get(job, {}), wins["new"].get(job, {})
    if set(a) != set(b):
        gf_diff.append((job, "game sets differ", sorted(a), sorted(b)))
    for gi in sorted(set(a) & set(b)):
        gf_n += 1
        if a[gi] == b[gi]:
            gf_same += 1
        else:
            gf_diff.append((job, gi, a[gi], b[gi]))
p("GOLDFISH IDENTITY (ctrl_block 0; GF__ = baseline40-v4 jobs, GI__ = arm (a) cells with ctrl_block/ctrl_attack "
  "removed): %d / %d games identical (win turn + digest)" % (gf_same, gf_n))
for x in gf_diff[:20]:
    p("  DIFF", x)


# ---- per cell -------------------------------------------------------------------------------------------------------
def by_game(tag, job):
    g = defaultdict(list)
    for r in inj[tag].get(job, []):
        if r.get("phase") in ("block", "attack"):
            g[r["gi"]].append(r)
    return g


def sig(r):
    if r["phase"] == "block":
        return ("block", r["round"], tuple(r.get("plan") or []))
    return ("attack", r["round"], r.get("rule_mask"), tuple(r.get("declared") or []), tuple(r.get("cands") or []))


def names(r):
    if r["phase"] == "block":
        return {x.split(">", 1)[1] for x in (r.get("plan") or [])} | {x.split(">", 1)[0] for x in (r.get("plan") or [])
                                                                       if not x.startswith("Body:")}
    return {c.split("|")[1] for c in (r.get("cands") or [])}


per = defaultdict(lambda: {"cells": 0, "moved": 0, "d": [], "first": Counter(), "gang_first": 0, "names": Counter(),
                           "fixed_first": 0, "cl": defaultdict(list), "dK_by_first": Counter(), "multi_new": 0,
                           "multi_v4": 0, "blk": 0})
missing = 0
for job, m in meta.items():
    dk = m["deck"]
    gv, gn = by_game("v4", job), by_game("new", job)
    for gi in m["gis"]:
        a, b = wins["v4"].get(job, {}).get(gi), wins["new"].get(job, {}).get(gi)
        if a is None or b is None:
            missing += 1
            continue
        s = per[dk]
        s["cells"] += 1
        ka = cg.kill_round(a[0], m["cap"]) or UNWON
        kb = cg.kill_round(b[0], m["cap"]) or UNWON
        s["d"].append(kb - ka)
        s["cl"][(gi, a[1], b[1])].append(kb - ka)
        lv, ln = gv.get(gi, []), gn.get(gi, [])
        for r in ln:
            if r["phase"] == "block":
                s["blk"] += 1
                s["multi_new"] += int(r.get("multi") or 0)
        if a[1] == b[1]:
            continue
        s["moved"] += 1
        kind, nm, gang = "other", set(), False
        for x, y in zip(lv, ln):
            if sig(x) != sig(y):
                kind = x["phase"] if x["phase"] == y["phase"] else "mixed"
                nm = names(x) | names(y)
                gang = y["phase"] == "block" and int(y.get("multi") or 0) > 0
                break
        s["first"][kind] += 1
        s["dK_by_first"][kind] += kb - ka
        if gang:
            s["gang_first"] += 1
        if nm & FIXED:
            s["fixed_first"] += 1
        for n in nm:
            s["names"][n] += 1

p("\nPER-CELL CENSUS (arm (a): rule + hold, cap none, bodies; 14 EE games x 6 gauntlet seeds; %d cells missing)" %
  missing)
p("%-13s %6s %6s %6s %7s %6s %6s %6s %5s %5s %18s %18s" % (
    "deck", "cells", "moved", "pairs", "mvpairs", "1stAtk", "1stBlk", "1stOth", "gang", "fixd", "dK mean (naive se)",
    "dK (cluster se)"))
summ = {}
allcl = []
for dk in sorted(per):
    s = per[dk]
    m_, se_ = mse(s["d"])
    N = len(s["d"])
    cl = s["cl"]
    mean = sum(sum(v) for v in cl.values()) / N
    var = sum((sum(v) - len(v) * mean) ** 2 for v in cl.values()) * len(cl) / max(1, len(cl) - 1) / N ** 2
    mv = sum(1 for c in cl if c[1] != c[2])
    p("%-13s %6d %6d %6d %7d %6d %6d %6d %5d %5d %+8.3f (%.3f)   %+8.3f (%.3f)" % (
        dk, s["cells"], s["moved"], len(cl), mv, s["first"]["attack"], s["first"]["block"],
        s["first"]["other"] + s["first"]["mixed"], s["gang_first"], s["fixed_first"], m_, se_, mean, math.sqrt(var)))
    summ[dk] = {"cells": s["cells"], "moved": s["moved"], "pairs": len(cl), "moved_pairs": mv, "dK": mean,
                "dK_cluster_se": math.sqrt(var), "dK_naive_se": se_, "first": dict(s["first"]),
                "dK_by_first": dict(s["dK_by_first"]), "gang_first": s["gang_first"], "fixed_first": s["fixed_first"],
                "combats_new": s["blk"], "gang_blocked_attackers_new": s["multi_new"],
                "top_names": s["names"].most_common(8)}
p("columns: pairs = distinct game pairs (gi, v4 digest, new digest), the cluster unit; 1stAtk/1stBlk = moved cells whose"
  " first differing [ctrl-inject] line is an attack (hold-back) / block declaration, 1stOth = none before the outcome"
  " (a search butterfly or a combat resolution change); gang = the new side's first differing block has a gang;"
  " fixd = a C-fixed creature named in the first differing line; dK = kill round new - v4 (unwon = 16)")
p("\nTOP CARDS in the first differing line, per deck (moved cells):")
for dk in sorted(per):
    if per[dk]["moved"]:
        p("  %-13s %s" % (dk, ", ".join("%s %d" % x for x in per[dk]["names"].most_common(6))))
p("\nBIGGEST CLUSTERS (distinct game pairs by |sum dK|):")
big = []
for dk in per:
    for c, v in per[dk]["cl"].items():
        if c[1] != c[2]:
            big.append((abs(sum(v)), dk, c[0], len(v), sum(v)))
for x in sorted(big, reverse=True)[:12]:
    p("  %-13s gi %d cells %d sum dK %+d" % x[1:])

# ---- E via the replay pipeline --------------------------------------------------------------------------------------
P = [sys.executable, os.path.join(W, "scripts/control_replay.py")]
res = {}
for tag, extra in (("v4", []), ("new", ["--allow-stale"])):
    mp = os.path.join(D, "map_" + tag)
    os.makedirs(mp, exist_ok=True)
    if tag == "new" and not os.path.exists(os.path.join(mp, "freeze.json")):
        import shutil
        shutil.copy(os.path.join(D, "map_v4", "freeze.json"), os.path.join(mp, "freeze.json"))
    for fn in os.listdir(mp):
        if fn.endswith(".jsonl"):
            os.remove(os.path.join(mp, fn))
    for half in ("A", "B"):
        subprocess.check_call(P + ["ingest", os.path.join(D, "run_%s_%s" % (tag, half)), "--mapping-dir", mp] + extra)
    outp = os.path.join(D, "results_%s.json" % tag)
    subprocess.check_call(P + ["assemble", "--schedule", SCHED, "--baseline-dir", BASE, "--decks", DECKS,
                               "--cap", "none", "--ctrl-block", "rule", "--ctrl-attack", "hold",
                               "--games-subset", os.path.join(D, "subset.json"), "--gauntlet-seeds", SEEDS,
                               "--mapping-dir", mp, "--no-without", "--out", outp] + extra)
    res[tag] = json.load(open(outp))
E = {}
for form in ("chain", "prefix"):
    p("\nE (%s form, H %d), per gauntlet deck, paired by EE game (se over the 14 EE games; optimistic, EE games share"
      " gauntlet games):" % (form, H))
    ga = {g["game"]: cs.score_game(g, H, form) for g in res["v4"]["games"]}
    gb = {g["game"]: cs.score_game(g, H, form) for g in res["new"]["games"]}
    games = sorted(set(ga) & set(gb))
    dd = {}
    for dk in DECKS.split(","):
        xs = [gb[g]["per_deck"][dk] - ga[g]["per_deck"][dk] for g in games]
        ea = mse([ga[g]["per_deck"][dk] for g in games])[0]
        m2, s2 = mse(xs)
        dd[dk] = {"E_v4": ea, "dE": m2, "se": s2, "games": len(games),
                  "moved": sum(1 for x in xs if abs(x) > 1e-12)}
        p("  E_%-13s v4 %.4f  dE_d %+.4f (se %.4f)  EE games %d, moved %d" % (dk, ea, m2, s2, len(games),
                                                                             dd[dk]["moved"]))
    tot = sum(v["dE"] for v in dd.values()) / 65
    tse = math.sqrt(sum(v["se"] ** 2 for v in dd.values())) / 65
    p("  full-gauntlet E (65 decks, equal weight) from these 13, if the other 52 do not move: %+.4f (se %.4f)"
      % (tot, tse))
    E[form] = dd
json.dump({"goldfish": {"n": gf_n, "same": gf_same, "diff": gf_diff[:50]}, "per_deck": summ, "E": E},
          open(os.path.join(D, "census.json"), "w"), indent=1)
with open(os.path.join(D, "census.txt"), "w") as f:
    f.write("\n".join(out_lines) + "\n")
