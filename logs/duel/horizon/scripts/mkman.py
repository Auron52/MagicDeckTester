#!/usr/bin/env python3
"""Horizon census, stage 2: counterfactual arms on the predicted LOSER of sampled decided deals.

Arms (all changes on the loser L only, after its mulligan; the opponent and both mulligans unchanged, except Fdb):
  S   shipped settings (the baseline on this binary)
  S2  L turn budget 101 ms (a 1% perturbation: the churn base rate)
  Fd  L forecast = L's OWN search depth (EE/Merfolk/Burn 5, Stompy/Cyclone 6), shipped depth + budget
                                                                 -> first here: forecast LENGTH at shipped settings
  Fdb BOTH sides' forecasts = their own depth (the symmetric setting; matchup balance + forecast cost at 5/6 turns)
  B4  L turn budget 400 ms (4x)                                  -> recovers: class (a) inside the horizon
  D8  B4 + L turn depth 8                                        -> recovers first here: (b) beyond our horizon
  F8  D8 + L forecast 8 turns                                    -> first here: (c) beyond the opponent forecast
  C   F8 + L's forecasts on the opponent's REAL hand/library     -> first here: (d) hidden information
Fd / Fdb added 2026-12-22 after the USER: "5-6 turns ahead for ourselves is pretty reasonable, but forecasting the
opponent 3 turns is almost certainly an issue." The deal sample (rng 20261222) is unchanged from v1 (mkman_v1.py).
Usage: mkman.py out_manifest.json"""
import json, sys, random, collections, os

S = "/workspaces/MagicDeckTester/build/scratch/duel"
inv = [json.loads(l) for l in open(S + "/horizon/inv.jsonl")]
sets = [("set1", S + "/castorder/ab/manifest.json", "CO_generic__", {"EE_loss": 7, "opp_loss": 3}),
        ("set2", S + "/fetch-defer/ab/manifest.json", "FDOFF__", {"EE_loss": 2, "opp_loss": 1})]
# Play depth per deck (census.md section 0, from the [play] lines of castorder/ab + threat-tiers/ab; the dry parse
# re-checks it). Depth counts ROUNDS; develop_turns counts the other side's turns.
DEPTH = {"Enchanted Evening": 5, "Merfolk": 5, "Burn": 5, "Midrange Burn": 5, "Stompy Surprise": 6,
         "Unpredictable Cyclone": 6}
ARMS = ["S", "S2", "Fd", "Fdb", "B4", "D8", "F8", "C"]
FIXED = {
    "S":  {},
    "S2": {"turn_budget_ms": 101},
    "B4": {"turn_budget_ms": 400},
    "D8": {"turn_budget_ms": 400, "turn_depth": 8},
    "F8": {"turn_budget_ms": 400, "turn_depth": 8, "develop_turns": 8},
    "C":  {"turn_budget_ms": 400, "turn_depth": 8, "develop_turns": 8, "fc_real": True},
}
deckname = lambda p: os.path.basename(os.path.dirname(p))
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
        opp = deckname(spec[name]["duel"]["deck"])
        by[(opp, "EE_loss" if r["winner"] == "B" else "opp_loss")].append(name)
    for (opp, kind), names in sorted(by.items()):
        names.sort()
        rng.shuffle(names)
        for name in names[:quota[kind]]:
            loser = "a" if kind == "EE_loss" else "b"
            picked.append(dict(set=tag, job=name, opp=opp, kind=kind, loser=loser))
            base = spec[name]
            dep = {"a": DEPTH[deckname(base["deck"])], "b": DEPTH[deckname(base["duel"]["deck"])]}
            for arm in ARMS:
                j = json.loads(json.dumps(base))
                j["name"] = "HZ_%s__%s__%s" % (arm, tag, name)
                j["duel"]["log"] = True
                if arm == "Fd":
                    ch = {loser: {"develop_turns": dep[loser]}}
                elif arm == "Fdb":
                    ch = {s: {"develop_turns": dep[s]} for s in ("a", "b")}
                else:
                    ch = {loser: FIXED[arm]}
                for side, kv in ch.items():
                    for k, v in kv.items():
                        j["duel"]["%s_%s" % (side, k)] = v
                j.pop("weight", None)
                jobs.append(j)
json.dump({"jobs": jobs}, open(sys.argv[1], "w"), indent=1)
json.dump(picked, open(os.path.splitext(sys.argv[1])[0] + "_picked.json", "w"), indent=1)
c = collections.Counter((p["set"], p["opp"], p["kind"]) for p in picked)
for k in sorted(c):
    print(k, c[k])
print("deals", len(picked), "jobs", len(jobs))
