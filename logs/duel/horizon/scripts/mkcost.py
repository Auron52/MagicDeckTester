#!/usr/bin/env python3
"""Cost probe for a two-sided playout leaf: the beyond-horizon policy (depth 0) on BOTH sides through the duel channel,
whole games from the deal (an upper bound on one leaf playout, which starts mid-game), versus the one-sided goldfish
depth-0 game (what today's rollout leaf costs per turn). 10 castorder deals per EE matchup.
  P0  duel, both sides depth 0, nc_k 1, no forecast (develop off), race off, responses on
  P0r duel, as P0 with responses off (the cheapest channel playout)
  G0  goldfish depth 0 (no duel block), each deck alone
Usage: mkcost.py out.json"""
import json, sys, collections, os
S = "/workspaces/MagicDeckTester/build/scratch/duel"
spec = json.load(open(S + "/castorder/ab/manifest.json"))["jobs"]
per = collections.defaultdict(list)
for j in spec:
    if j["name"].startswith("CO_generic__"):
        per[j["name"].split("__")[1]].append(j)
jobs = []
for opp, js in sorted(per.items()):
    for j in sorted(js, key=lambda x: x["name"])[:10]:
        for arm, ch in (("P0", {"respond": "on"}), ("P0r", {"respond": "off"})):
            k = json.loads(json.dumps(j))
            k["name"] = "HC_%s__%s" % (arm, j["name"])
            k["depth"] = 0
            k["ignore_play_profile"] = True   # v2: Burn's value_play depth lock refused depth 0 (cost.DONE rc=1)
            k.pop("weight", None)
            d = k["duel"]
            for key in ("a_turn_budget_ms", "b_turn_budget_ms"):
                d.pop(key, None)
            d.update(depth=0, a_nc_k=1, b_nc_k=1, develop="off", race="off", log=False, **ch)
            jobs.append(k)
        for side in ("A", "B"):
            g = {"name": "HC_G0%s__%s" % (side, j["name"]), "games": 1, "max_turns": 15, "depth": 0,
                 "budget_ms": 20, "ignore_play_profile": True}
            if side == "A":
                g.update(deck=j["deck"], profile=j["profile"], seed=j["seed"], game_index=j["game_index"])
            else:
                g.update(deck=j["duel"]["deck"], profile=j["duel"]["profile"], seed=j["duel"]["seed"],
                         game_index=j["duel"]["game_index"])
            jobs.append(g)
json.dump({"jobs": jobs}, open(sys.argv[1], "w"), indent=1)
print("jobs", len(jobs))
