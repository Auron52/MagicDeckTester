#!/usr/bin/env python3
"""Batch D: 5c budget escalation of every d5 b20 outlier (win turn >= 7) at b200 / b2000 / d8 b0; d8 b0 recovery of
the one game MTG_ELVES_TAP_ORDER ON plays slower than OFF; decks/Elves byte-identity (stage-2 after-gapfix digests)."""
import json
DECK = "decks/Wellwisher Elves/Wellwisher Elves.cod"
PROF = "decks/Wellwisher Elves/Wellwisher Elves.profile.json"
STD, HG = 9401001, 9402001
jobs = []
def one(name, fmt, gi, depth, budget, flags=None):
    j = {"name": name, "deck": DECK, "profile": PROF, "games": 1, "seed": (STD if fmt == "std" else HG) + gi,
         "game_index": gi, "depth": depth, "budget_ms": budget, "weight": 100 if budget == 0 else 10}
    if fmt == "hg": j.update({"starting_life": 30, "opponent_heads": 2})
    if flags: j["flags"] = flags
    jobs.append(j)
out = [("std", g) for g in (305, 369, 487)] + [("hg", g) for g in (181, 137, 227, 345, 401, 267, 467, 400, 444, 573, 569)]
for fmt, gi in out:
    for b in (200, 2000): one(f"esc_b{b}.{fmt}{gi}", fmt, gi, 5, b)
    one(f"esc_d8b0.{fmt}{gi}", fmt, gi, 8, 0)
one("tap_on_d8b0.std756", "std", 756, 8, 0)
one("tap_off_d8b0.std756", "std", 756, 8, 0, {"MTG_ELVES_TAP_ORDER": False})
for j in json.load(open("/workspaces/MagicDeckTester/build/scratch/wwelves/elves_ident.json"))["jobs"]:
    j["name"] = "elvesid." + j["name"]; jobs.append(j)
json.dump({"jobs": jobs}, open("/workspaces/MagicDeckTester/build/scratch/wwelves/s5/batchD.json", "w"), indent=1)
print(len(jobs), "jobs")
