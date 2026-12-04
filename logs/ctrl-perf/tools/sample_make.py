#!/usr/bin/env python3
"""Stratified single-game sample of v4 pass7's remaining work: K games per deck (seeded), one job per game.
usage: sample_make.py <out.json> [K] [rng_seed]"""
import copy, json, random, sys, collections
V = "/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_v4"
out = sys.argv[1]; K = int(sys.argv[2]) if len(sys.argv) > 2 else 3; rs = int(sys.argv[3]) if len(sys.argv) > 3 else 20261204
rng = random.Random(rs)
by = collections.defaultdict(list)
for j in json.load(open(V + "/pass7/manifest.json"))["jobs"]:
    d = j["name"].split("__")[1]
    skip = set(j.get("skip_games", []))
    for k in range(j["games"]):
        gi = j["game_index"] + k
        if gi in skip: continue
        by[d].append((j, gi))
jobs = []
for d in sorted(by):
    for j, gi in rng.sample(by[d], min(K, len(by[d]))):
        k = copy.deepcopy(j); k.pop("skip_games", None)
        base = j["seed"] - j["game_index"]
        k["name"] = "%s__g%d" % (j["name"], gi)
        k["games"], k["seed"], k["game_index"] = 1, base + gi, gi
        jobs.append(k)
json.dump({"jobs": jobs}, open(out, "w"), indent=0)
print(len(jobs), "jobs over", len(by), "decks")
