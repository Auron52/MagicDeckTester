#!/usr/bin/env python3
"""Aggregate losses.jsonl into the static horizon tables (markdown on stdout)."""
import json, sys, collections, statistics

SMALL = {"Enchanted Evening": "EE", "Stompy Surprise": "Stompy", "Merfolk": "Merfolk",
         "Unpredictable Cyclone": "Cyclone", "Burn": "Burn", "Midrange Burn": "MidBurn"}
recs = [json.loads(l) for l in open(sys.argv[1])]
recs = [r for r in recs if r["loser_deck"] in SMALL and r["opp_deck"] in SMALL]
grp = collections.defaultdict(list)
for r in recs:
    grp[(SMALL[r["loser_deck"]], SMALL[r["opp_deck"]])].append(r)

print("| loser vs opp | n | death rnd | final life | dmg: opp combat / opp noncombat / opp instant on our turn / own turn | "
      "kill turn: board-visible only / new attackers / burn in kill turn | fc saw kill at dist 1 | fc saw kill at dist 2 | "
      "burn under-forecast (3-turn window, dist<=3) |")
print("|---|---|---|---|---|---|---|---|---|")
for k in sorted(grp, key=lambda k: -len(grp[k])):
    rs = grp[k]
    n = len(rs)
    dr = statistics.mean(r["death_round"] for r in rs)
    fl = statistics.mean(r["final_life"] for r in rs)
    tot = collections.Counter()
    for r in rs:
        tot.update(r["dmg"])
    T = sum(tot.values()) or 1
    dmg = "%.0f / %.0f / %.0f / %.0f %%" % tuple(100 * tot[x] / T for x in
                                               ("opp_combat", "opp_noncombat", "opp_instant_on_our_turn", "own_turn"))
    vis = sum(1 for r in rs if not r["k_att_new"] and not r["last_round"].get("opp_noncombat") and r["k_att_old"])
    new = sum(1 for r in rs if r["k_att_new"])
    brn = sum(1 for r in rs if r["last_round"].get("opp_noncombat") or r["last_round"].get("opp_instant_on_our_turn"))
    def saw(d):
        a = b = 0
        for r in rs:
            for f in r["fc"]:
                if f["dist"] == d:
                    b += 1
                    a += 1 if f["fc_len"] < 3 else 0
        return "%d/%d" % (a, b)
    under = tot_fc = 0
    for r in rs:
        for f in r["fc"]:
            if f["dist"] <= 3:
                tot_fc += 1
                if f["act_burn"] + f["act_instant"] > f["fc_burn"]:
                    under += 1
    print("| %s vs %s | %d | %.1f | %.1f | %s | %d / %d / %d | %s | %s | %d/%d |" %
          (k[0], k[1], n, dr, fl, dmg, vis, new, brn, saw(1), saw(2), under, tot_fc))
