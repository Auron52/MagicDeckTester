#!/usr/bin/env python3
"""gen_ab.py <out.json> [scale]: identity A/B of MTG_LODGE_DEAD_UNTAP_FOLD, ON vs =0, one pooled manifest, arms
innermost (each deck/format block is emitted as off then on, adjacent). d5 b20 (the play setting), fresh held-out
seeds: std 9421001 (+gi), 2HG 9422001 (+gi). Wellwisher Elves, decks/Elves, Selesnya Lifegain (std; 2HG too when the
deck holds a Lodge -- all three do), plus a Stompy Surprise std block (no Lodge: must be byte-identical)."""
import json, sys
out = sys.argv[1]
scale = float(sys.argv[2]) if len(sys.argv) > 2 else 1.0
F = "MTG_LODGE_DEAD_UNTAP_FOLD"
# depth/budget: Wellwisher Elves has no sidecar, so d5 b20 (the built-in play default). Elves, Selesnya Lifegain and
# Stompy Surprise carry an ENABLED value_play block (d6 b20) and the engine REFUSES an explicit --depth for them, so
# their jobs omit depth/budget and play at their own play setting (None below).
decks = (("ww", "decks/Wellwisher Elves/Wellwisher Elves.cod", "decks/Wellwisher Elves/Wellwisher Elves.profile.json", 1000, 500, 5),
         ("el", "decks/Elves/Elves.cod", "decks/Elves/Elves.profile.json", 1000, 500, None),
         ("sel", "decks/Selesnya Lifegain/Selesnya Lifegain.cod", "decks/Selesnya Lifegain/Selesnya Lifegain.profile.json", 1000, 0, None),
         ("stompy", "decks/Stompy Surprise/Stompy Surprise.cod", "decks/Stompy Surprise/Stompy Surprise.profile.json", 200, 0, None))
jobs = []
for tag, deck, prof, nstd, nhg, depth in decks:
    for fmt, base, g in (("std", 9421001, nstd), ("hg", 9422001, nhg)):
        g = int(round(g * scale))
        if g <= 0:
            continue
        for arm, val in (("off", False), ("on", True)):
            j = {"name": f"{arm}.{tag}{fmt}", "deck": deck, "profile": prof, "games": g, "seed": base, "flags": {F: val}}
            if depth is not None:
                j["depth"] = depth; j["budget_ms"] = 20
            if fmt == "hg":
                j["starting_life"] = 30; j["opponent_heads"] = 2
            jobs.append(j)
json.dump({"jobs": jobs}, open(out, "w"), indent=1)
print(len(jobs), "jobs", sum(j["games"] for j in jobs), "games")
