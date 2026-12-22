#!/usr/bin/env python3
"""Horizon census, stage 2: counterfactual arms on the predicted LOSER of sampled decided deals.

Arms (all changes on the loser L only, after its mulligan; the opponent and both mulligans unchanged):
  S   shipped settings (the baseline on this binary)
  S2  L turn budget 101 ms (a 1% perturbation: the churn base rate)
  B4  L turn budget 400 ms (4x)                                  -> recovers: class (a) inside the horizon
  D8  B4 + L turn depth 8                                        -> recovers first here: (b) beyond our horizon
  F8  D8 + L forecast 8 turns                                    -> first here: (c) beyond the opponent forecast
  C   F8 + L's forecasts on the opponent's REAL hand/library     -> first here: (d) hidden information
Usage: mkman.py out_manifest.json"""
import json, sys, random, collections, os

S = "/workspaces/MagicDeckTester/build/scratch/duel"
inv = [json.loads(l) for l in open(S + "/horizon/inv.jsonl")]
sets = [("set1", S + "/castorder/ab/manifest.json", "CO_generic__", {"EE_loss": 7, "opp_loss": 3}),
        ("set2", S + "/fetch-defer/ab/manifest.json", "FDOFF__", {"EE_loss": 2, "opp_loss": 1})]
ARMS = {
    "S":  {},
    "S2": {"turn_budget_ms": 101},
    "B4": {"turn_budget_ms": 400},
    "D8": {"turn_budget_ms": 400, "turn_depth": 8},
    "F8": {"turn_budget_ms": 400, "turn_depth": 8, "develop_turns": 8},
    "C":  {"turn_budget_ms": 400, "turn_depth": 8, "develop_turns": 8, "fc_real": True},
}
rng = random.Random(20261222)
jobs = []
picked = []
for tag, man, prefix, quota in sets:
    spec = {j["name"]: j for j in json.load(open(man))["jobs"]}
    res = {r["job"]: r for r in inv if r["job"] in spec and r["job"].startswith(prefix)}
    by = collections.defaultdict(list)
    for name, r in res.items():
        if r["winner"] not in ("A", "B"):
            continue
        opp = os.path.basename(os.path.dirname(spec[name]["duel"]["deck"]))
        by[(opp, "EE_loss" if r["winner"] == "B" else "opp_loss")].append(name)
    for (opp, kind), names in sorted(by.items()):
        names.sort()
        rng.shuffle(names)
        for name in names[:quota[kind]]:
            loser = "a" if kind == "EE_loss" else "b"
            picked.append(dict(set=tag, job=name, opp=opp, kind=kind, loser=loser))
            base = spec[name]
            for arm, ch in ARMS.items():
                j = json.loads(json.dumps(base))
                j["name"] = "HZ_%s__%s__%s" % (arm, tag, name)
                j["duel"]["log"] = True
                for k, v in ch.items():
                    j["duel"]["%s_%s" % (loser, k)] = v
                j.pop("weight", None)
                jobs.append(j)
json.dump({"jobs": jobs}, open(sys.argv[1], "w"), indent=1)
json.dump(picked, open(os.path.splitext(sys.argv[1])[0] + "_picked.json", "w"), indent=1)
c = collections.Counter((p["set"], p["opp"], p["kind"]) for p in picked)
for k in sorted(c):
    print(k, c[k])
print("deals", len(picked), "jobs", len(jobs))
