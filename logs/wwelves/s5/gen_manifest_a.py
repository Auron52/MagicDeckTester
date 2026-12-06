#!/usr/bin/env python3
"""Stage 5 pooled batch A for Wellwisher Elves: 5b multi-depth sanity + the lever A/Bs (scaling prune, tap order,
Wellwisher fold), the 5i shed bound (MTG_SHED_WORST) and the discard classification (draft vs decks/Elves reading).
Every arm is paired with base.* on the same seed block (game seed = seed + gi)."""
import json
DECK = "decks/Wellwisher Elves/Wellwisher Elves.cod"
PROF = "decks/Wellwisher Elves/Wellwisher Elves.profile.json"
STD, HG = 9401001, 9402001
jobs = []
def job(arm, blk, depth, budget, games, fmt, flags=None):
    j = {"name": f"{arm}.{blk}", "deck": DECK, "profile": PROF, "games": games,
         "seed": STD if fmt == "std" else HG, "depth": depth, "budget_ms": budget if depth > 0 else 0}
    if fmt == "hg":
        j["starting_life"] = 30; j["opponent_heads"] = 2
    if flags:
        j["flags"] = flags
    jobs.append(j)
# 5b: d0 / d3 b10 / d5 b20 (the play setting), std and 2HG.
job("base", "d0std", 0, 0, 2000, "std"); job("base", "d3std", 3, 10, 400, "std"); job("base", "d5std", 5, 20, 1000, "std")
job("base", "d0hg", 0, 0, 1000, "hg");   job("base", "d3hg", 3, 10, 300, "hg");   job("base", "d5hg", 5, 20, 600, "hg")
# Lever arms at the play setting.
for arm, fl in (("noscale", {"MTG_ELVES_SCALING_PRUNE": False}),
                ("notap",   {"MTG_ELVES_TAP_ORDER": False}),
                ("nofold",  {"MTG_WWELVES_WELLWISHER_FOLD": False}),
                ("elvesdisc", {"MTG_WWELVES_DISCARD_DRAFT": False})):
    job(arm, "d5std", 5, 20, 1000, "std", fl); job(arm, "d5hg", 5, 20, 600, "hg", fl)
# 5i shed bound: the rollout sheds the LAST-ranked candidate.
sw = {"MTG_SHED_WORST": True}
job("shedworst", "d3std", 3, 10, 400, "std", sw); job("shedworst", "d5std", 5, 20, 500, "std", sw)
job("shedworst", "d5hg", 5, 20, 300, "hg", sw);   job("shedworst", "d0std", 0, 0, 2000, "std", sw)
# 5c2 2HG companion (the script runs std only): the horizon-honest tie-break OFF.
lf = {"MTG_LEAF_GRADE_NOWIN": False}
job("leafoff", "d5std", 5, 20, 1000, "std", lf); job("leafoff", "d5hg", 5, 20, 600, "hg", lf)
json.dump({"jobs": jobs}, open("/workspaces/MagicDeckTester/build/scratch/wwelves/s5/batchA.json", "w"), indent=1)
print(len(jobs), "jobs", sum(j["games"] for j in jobs), "games")
