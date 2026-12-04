#!/usr/bin/env python3
"""Attribution arm: the BASE binary (ctrl-gang-rootcause mtg.fix = ad3a3cdb3 src: gang blocks + rampage fix, no audit)
with the v4 cards.json, on the census cells whose game moved (v4 digest != new digest) only."""
import json, os, sys
D = "/workspaces/MagicDeckTester/build/scratch/ctrl-keyword-audit/census"
sys.path.insert(0, "/workspaces/MagicDeckTester/.claude/worktrees/ctrl-keyword-audit/scripts")
import control_gauntlet as cg  # noqa: E402

def wins(tag):
    w = {}
    for h in "AB":
        d = os.path.join(D, "run_%s_%s" % (tag, h))
        for fn in os.listdir(d):
            if fn.endswith(".wins"):
                w[fn[:-5]] = cg.read_wins(os.path.join(d, fn))
    return w
a, b = wins("v4"), wins("new")
jobs = json.load(open(D + "/manifest_A.json"))["jobs"] + json.load(open(D + "/manifest_B.json"))["jobs"]
out, n = [], 0
for j in jobs:
    if j["name"].startswith("G"):
        continue
    mv = [gi for gi in a.get(j["name"], {}) if gi in b.get(j["name"], {}) and a[j["name"]][gi][1] != b[j["name"]][gi][1]]
    if not mv:
        continue
    k = dict(j)
    gi0 = j.get("game_index", 0)
    k["skip_games"] = [g for g in range(gi0, gi0 + j["games"]) if g not in mv]
    out.append(k)
    n += len(mv)
out.sort(key=lambda j: -j.get("weight", 0) * (j["games"] - len(j["skip_games"])) / j["games"])
json.dump({"jobs": out}, open(D + "/manifest_base.json", "w"), indent=1)
print("base arm: %d jobs, %d games" % (len(out), n))
