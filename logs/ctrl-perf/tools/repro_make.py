#!/usr/bin/env python3
"""Single-game repro manifests from a v4 pass manifest: repro_make.py <pass_manifest> <outdir> <tag> <job_name> <gi> [max_turns]"""
import copy, json, os, sys
man, outd, tag, name, gi = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], int(sys.argv[5])
cap = int(sys.argv[6]) if len(sys.argv) > 6 else 15
jobs = {j["name"]: j for j in json.load(open(man))["jobs"]}
j = jobs[name]
base = j["seed"] - j["game_index"]
k = copy.deepcopy(j)
k.pop("skip_games", None)
k["name"] = "%s__g%d__m%d" % (name, gi, cap)
k["games"], k["seed"], k["game_index"], k["max_turns"] = 1, base + gi, gi, cap
os.makedirs(outd, exist_ok=True)
json.dump({"jobs": [k]}, open(os.path.join(outd, "%s.json" % tag), "w"), indent=1)
print(tag, json.dumps(k)[:600])
