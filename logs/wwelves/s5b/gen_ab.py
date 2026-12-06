#!/usr/bin/env python3
"""gen_ab.py <out.json> <FLAG> [ww_std ww_hg el_std el_hg]: held-out with/without A/B of a heurarm lever at the play
setting (d5 b20), Wellwisher Elves AND decks/Elves (the lever lives in the shared ElvesBaseProvider).
Fresh seeds, disjoint from Stage 5's 9401001/9402001 blocks the 5e games were selected from: std 9411001, 2HG 9412001.
Arms: <tag>.off / <tag>.on, same seed -> paired per game (pairdiff.py <err> off on <blk>)."""
import json, sys
out, flag = sys.argv[1], sys.argv[2]
n = [int(x) for x in sys.argv[3:7]] if len(sys.argv) > 3 else [3000, 1500, 2000, 1000]
decks = (("ww", "decks/Wellwisher Elves/Wellwisher Elves.cod", "decks/Wellwisher Elves/Wellwisher Elves.profile.json", n[0], n[1]),
         ("el", "decks/Elves/Elves.cod", "decks/Elves/Elves.profile.json", n[2], n[3]))
jobs = []
for arm, val in (("off", False), ("on", True)):
    for tag, deck, prof, nstd, nhg in decks:
        for fmt, base, g in (("std", 9411001, nstd), ("hg", 9412001, nhg)):
            j = {"name": f"{arm}.{tag}{fmt}", "deck": deck, "profile": prof, "games": g, "seed": base,
                 "depth": 5, "budget_ms": 20, "flags": {flag: val}}
            if fmt == "hg":
                j["starting_life"] = 30; j["opponent_heads"] = 2
            jobs.append(j)
json.dump({"jobs": jobs}, open(out, "w"), indent=1)
print(len(jobs), "jobs", sum(j["games"] for j in jobs), "games")
