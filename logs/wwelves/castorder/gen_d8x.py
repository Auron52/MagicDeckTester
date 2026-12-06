#!/usr/bin/env python3
"""gen_d8x.py <out.json> <arms> <blk:base:gi>...: each game at --depth 8 --budget-ms 0, one-game jobs, ONE batch.
blk = elstd / elhg / wwstd / wwhg; base = the block's seed base (seed = base + gi, game_index = gi).
arms (comma list): off / list (engine pay check) / listM (hand-walk judge) / listV (list + Visionary first, engine)."""
import json, sys
out, arms = sys.argv[1], sys.argv[2].split(",")
D = {"el": ("decks/Elves/Elves.cod", "decks/Elves/Elves.profile.json"),
     "ww": ("decks/Wellwisher Elves/Wellwisher Elves.cod", "decks/Wellwisher Elves/Wellwisher Elves.profile.json")}
F = {"off": {"MTG_ELVES_CAST_ORDER": False}, "list": {"MTG_ELVES_CAST_ORDER": True},
     "listM": {"MTG_ELVES_CAST_ORDER": True, "MTG_ELVES_ENGINE_PAY": False},
     "listV": {"MTG_ELVES_CAST_ORDER": True, "MTG_ELVES_ORDER_VIS_FIRST": True},
     "listX": {"MTG_ELVES_CAST_ORDER": True, "MTG_ELVES_ORDER_XROADS_LATE": True},
     "listVX": {"MTG_ELVES_CAST_ORDER": True, "MTG_ELVES_ORDER_VIS_FIRST": True, "MTG_ELVES_ORDER_XROADS_LATE": True}}
jobs = []
for g in sys.argv[3:]:
    blk, base, gi = g.split(":"); gi = int(gi); base = int(base); deck, prof = D[blk[:2]]
    for arm in arms:
        if arm.startswith("listV") and blk[:2] != "el": continue
        j = {"name": f"{arm}.{blk}{base % 100000}", "deck": deck, "profile": prof, "games": 1, "seed": base + gi,
             "game_index": gi, "depth": 8, "budget_ms": 0, "ignore_play_profile": True, "flags": dict(F[arm])}
        if blk.endswith("hg"): j["starting_life"] = 30; j["opponent_heads"] = 2
        jobs.append(j)
json.dump({"jobs": jobs}, open(out, "w"), indent=1); print(len(jobs), "jobs")
