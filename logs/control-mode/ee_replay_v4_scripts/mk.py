#!/usr/bin/env python3
"""Write the memtest manifests from pass 3's manifest (read-only).

identity: plain.json vs cell.json (same jobs; cell.json adds a never-firing condemn block + a shared cell, drip 1).
peak RSS: one single-game manifest per (job, gi) that was in flight at pass 3's RSS-cap abort, run as its own process.
"""
import copy
import json

R = "/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_v4"
T = R + "/memtest"
jobs = {j["name"]: j for j in json.load(open(R + "/pass3/manifest.json"))["jobs"]}

names = ["XA__gods__4b83d89da0__c15", "XA__gods__74fffad2fd__c15", "XA__gods__3ae2dc8d8b__c15",
         "XC__snow__42ae677c6c__c15"]
plain = [copy.deepcopy(jobs[n]) for n in names]
json.dump({"jobs": plain}, open(T + "/plain.json", "w"), indent=1)
cell = [copy.deepcopy(jobs[n]) for n in names]
for j in cell[:2] + cell[3:]:
    j["cell"] = "heavy:test"
json.dump({"condemn": {"max_game_sec": 1e9, "never_condemn_depth": -1, "drip": 1}, "jobs": cell},
          open(T + "/cell.json", "w"), indent=1)

single = [("XC__snow__42ae677c6c__c15", 6), ("XC__snow__356c4d6bff__c15", 8), ("XC__snow__fe8d5dabd9__c15", 10),
          ("XC__snow__a14e86cf13__c15", 2), ("XA__merfolkturns__5e0e63298d__c15", 16),
          ("XA__merfolkturns__b8fabbf959__c15", 14), ("XA__merfolkturns__7753dbb0e4__c15", 10),
          ("XA__merfolkturns__8aeecf6808__c15", 0)]
tags = []
for name, gi in single:
    j = copy.deepcopy(jobs[name])
    assert j["game_index"] <= gi < j["game_index"] + j["games"], (name, gi)
    assert gi not in j.get("skip_games", []), (name, gi)
    j["seed"] = j["seed"] + (gi - j["game_index"])
    j["game_index"] = gi
    j["games"] = 1
    j.pop("skip_games", None)
    j.pop("same_seed_inflight", None)
    tag = "%s_gi%d" % (name.split("__")[1] + "_" + name.split("__")[2][:6], gi)
    json.dump({"jobs": [j]}, open(T + "/single_%s.json" % tag, "w"), indent=1)
    tags.append(tag)
open(T + "/singles.txt", "w").write("\n".join(tags) + "\n")
print("manifests written:", len(tags), "singles")
