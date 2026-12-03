#!/usr/bin/env python3
"""Single-game Hinata repros from arm (a)'s pass1 manifest: each (job, gi) at max_turns 15 and 9 (v1's typical
chain cap), one manifest per lane process (threads 1, MTG_TURN_CENSUS)."""
import copy
import json
import os
import sys

R = "/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_v4/pass1/manifest.json"
OUT = os.path.dirname(os.path.abspath(__file__))
CELLS = [("XA__hinata__0ca4073319__c15", 13), ("XA__hinata__bd59a9110c__c15", 10)]
jobs = {j["name"]: j for j in json.load(open(R))["jobs"] if j["name"] in {c[0] for c in CELLS}}
for idx, (name, gi) in enumerate(CELLS):
    j = jobs[name]
    base = j["seed"] - j["game_index"]
    out = []
    for cap in (15, 9):
        k = copy.deepcopy(j)
        k.pop("skip_games", None)
        k["name"] = "%s__g%d__m%d" % (name, gi, cap)
        k["games"], k["seed"], k["game_index"], k["max_turns"] = 1, base + gi, gi, cap
        out.append(k)
    with open(os.path.join(OUT, "m%d.json" % idx), "w") as f:
        json.dump({"jobs": out}, f, indent=1)
    print(idx, name, gi, json.dumps(out[0])[:400])
