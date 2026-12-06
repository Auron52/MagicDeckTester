#!/usr/bin/env python3
"""gen_ab.py <out.json> [scale]: identity A/B of MTG_LODGE_DEAD_UNTAP_FOLD, ON vs =0, one pooled manifest, arms
innermost (each deck/format block is emitted as off then on, adjacent). d5 b20 (the play setting), fresh held-out
seeds: std 9421001 (+gi), 2HG 9422001 (+gi). Wellwisher Elves, decks/Elves, Selesnya Lifegain (std; 2HG too when the
deck holds a Lodge -- all three do), plus a Stompy Surprise std block (no Lodge: must be byte-identical)."""
import json, sys
out = sys.argv[1]
scale = float(sys.argv[2]) if len(sys.argv) > 2 else 1.0
F = "MTG_LODGE_DEAD_UNTAP_FOLD"
decks = (("ww", "decks/Wellwisher Elves/Wellwisher Elves.cod", "decks/Wellwisher Elves/Wellwisher Elves.profile.json", 1000, 500),
         ("el", "decks/Elves/Elves.cod", "decks/Elves/Elves.profile.json", 1000, 500),
         ("sel", "decks/Selesnya Lifegain/Selesnya Lifegain.cod", "decks/Selesnya Lifegain/Selesnya Lifegain.profile.json", 1000, 0),
         ("stompy", "decks/Stompy Surprise/Stompy Surprise.cod", "decks/Stompy Surprise/Stompy Surprise.profile.json", 200, 0))
jobs = []
for tag, deck, prof, nstd, nhg in decks:
    for fmt, base, g in (("std", 9421001, nstd), ("hg", 9422001, nhg)):
        g = int(round(g * scale))
        if g <= 0:
            continue
        for arm, val in (("off", False), ("on", True)):
            j = {"name": f"{arm}.{tag}{fmt}", "deck": deck, "profile": prof, "games": g, "seed": base,
                 "depth": 5, "budget_ms": 20, "flags": {F: val}}
            if fmt == "hg":
                j["starting_life"] = 30; j["opponent_heads"] = 2
            jobs.append(j)
json.dump({"jobs": jobs}, open(out, "w"), indent=1)
print(len(jobs), "jobs", sum(j["games"] for j in jobs), "games")
