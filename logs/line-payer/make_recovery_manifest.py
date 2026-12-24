#!/usr/bin/env python3
"""Slower-game recovery manifest: every game the ON arm played slower than OFF, replayed at --depth 8 --budget-ms 0.
Input: ab_compare.py --moved TSV (arm, job, gi, off_wt, on_wt; unwon = 9). Output: one batch manifest per arm prefix.
usage: make_recovery_manifest.py MOVED.tsv AB_MANIFEST.json ARM_SUBSTRING OUT.json"""
import json, sys
moved, abm, arm, out = sys.argv[1:5]
base = {j["name"]: j for j in json.load(open(abm))["jobs"]}
jobs = []
for l in open(moved):
    a, job, gi, w0, w1 = l.rstrip("\n").split("\t")
    if not a.endswith(arm): continue
    j0 = base[job]; gi = int(gi)
    j = {"name": "%s_gi%d_off%s_on%s" % (job, gi, w0, w1), "deck": j0["deck"], "games": 1,
         "seed": j0["seed"] + gi, "game_index": gi, "depth": 8, "budget_ms": 0, "ignore_play_profile": True}
    if "profile" in j0: j["profile"] = j0["profile"]
    jobs.append(j)
json.dump({"jobs": jobs}, open(out, "w"), indent=1)
print(len(jobs), "jobs")
