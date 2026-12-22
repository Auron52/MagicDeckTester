#!/usr/bin/env python3
"""Forecast-length cost probe (2026-12-22): the affordability number for "forecast = own depth".
8 deals of the Part 2 sample (set 1: per EE matchup the first EE loss and the first opponent loss in
hz_manifest_picked.json), each played twice at SHIPPED depth and budget:
  HF3  both sides develop_turns 3 (shipped)
  HFd  both sides develop_turns = own play depth (EE/Merfolk/Burn 5, Stompy/Cyclone 6)  (= Part 2's Fdb arm)
  HBI  (Burn + Stompy EE-loss deals only) the levers SET EXPLICITLY to their defaults (a_/b_turn_depth = play depth,
       a_/b_develop_turns = 3, a_/b_fc_real = false): its digests must equal HF3's (the lever byte-identity check)
Read with fcost_read.py: per side, CPU per game / per round / per own turn, forecast (dev) CPU per forecast.
Usage: mkfcost.py out.json"""
import json, sys
H = "/workspaces/MagicDeckTester/build/scratch/duel/horizon"
man = {j["name"]: j for j in json.load(open(H + "/hz_manifest.json"))["jobs"]}
picked = json.load(open(H + "/hz_manifest_picked.json"))
seen, jobs = set(), []
for p in picked:
    if p["set"] != "set1" or (p["opp"], p["kind"]) in seen:
        continue
    seen.add((p["opp"], p["kind"]))
    for arm, src in (("HF3", "S"), ("HFd", "Fdb")):
        j = json.loads(json.dumps(man["HZ_%s__set1__%s" % (src, p["job"])]))
        j["name"] = "%s__%s" % (arm, p["job"])
        j["duel"]["log"] = False
        jobs.append(j)
    if p["kind"] == "EE_loss" and p["opp"] in ("Burn", "Stompy Surprise"):
        j = json.loads(json.dumps(man["HZ_S__set1__%s" % p["job"]]))
        j["name"] = "HBI__%s" % p["job"]
        dep = {"Burn": 5, "Stompy Surprise": 6}[p["opp"]]
        j["duel"].update(log=False, a_turn_depth=5, b_turn_depth=dep, a_develop_turns=3, b_develop_turns=3,
                         a_fc_real=False, b_fc_real=False)
        jobs.append(j)
jobs.sort(key=lambda j: ("cyclone" not in j["name"].lower(), j["name"]))   # the long Cyclone games first
json.dump({"jobs": jobs}, open(sys.argv[1], "w"), indent=1)
print("jobs", len(jobs), sorted(seen))
