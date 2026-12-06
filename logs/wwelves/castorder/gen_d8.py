#!/usr/bin/env python3
"""gen_d8.py <out.json> <blk:gi>...: each listed game at --depth 8 --budget-ms 0, arms off / on, one-game jobs in one batch.
blk = elstd / elhg / wwstd / wwhg (seeds std 9431001 + gi, 2HG 9432001 + gi). Extra arm via --arms off,on,both."""
import json, sys
out = sys.argv[1]; arms = ["off", "on"]
games = [a for a in sys.argv[2:] if not a.startswith("--")]
if "--arms" in sys.argv: arms = sys.argv[sys.argv.index("--arms") + 1].split(","); games = [g for g in games if g != ",".join(arms)]
D = {"el": ("decks/Elves/Elves.cod", "decks/Elves/Elves.profile.json"),
     "ww": ("decks/Wellwisher Elves/Wellwisher Elves.cod", "decks/Wellwisher Elves/Wellwisher Elves.profile.json")}
F = {"off": {"MTG_ELVES_CAST_ORDER": False}, "list": {"MTG_ELVES_CAST_ORDER": True}, "on": {"MTG_ELVES_CAST_ORDER": True},
     "listV": {"MTG_ELVES_CAST_ORDER": True, "MTG_ELVES_ORDER_VIS_FIRST": True},
     "offNF": {"MTG_ELVES_CAST_ORDER": False, "MTG_HASTE_DORK_X_POTENTIAL": False}}
import os
SB = int(os.environ.get("STD_BASE", "9431001")); HB = int(os.environ.get("HG_BASE", "9432001"))
jobs = []
for g in games:
    blk, gi = g.split(":"); gi = int(gi); deck, prof = D[blk[:2]]; hg = blk.endswith("hg")
    for arm in arms:
        j = {"name": f"{arm}.{blk}d8", "deck": deck, "profile": prof, "games": 1, "seed": (HB if hg else SB) + gi,
             "game_index": gi, "depth": 8, "budget_ms": 0, "ignore_play_profile": True, "flags": dict(F[arm])}
        if hg: j["starting_life"] = 30; j["opponent_heads"] = 2
        jobs.append(j)
json.dump({"jobs": jobs}, open(out, "w"), indent=1); print(len(jobs), "jobs")
