#!/usr/bin/env python3
"""gen_ab.py <out.json> [ww_std ww_hg el_std el_hg] [--chunk N]: held-out paired A/B of the Elves cast order
(MTG_ELVES_CAST_ORDER) in ONE pooled batch, arms INNERMOST (each chunk of games is emitted once per arm, side by side).
Arms: off (order 0, sink 0) / on (order 1, sink 0) / both (order 1, sink 1).
Wellwisher Elves at its play setting d5 b20; decks/Elves at ITS play setting d6 b20 (Elves.value.json value_play).
Fresh seeds: std 9431001 + gi, 2HG 9432001 + gi (2HG = starting_life 30 + opponent_heads 2).
Per game: python3 logs/wwelves/s5/pairdiff.py <err> off on <blk>   (blk = wwstd / wwhg / elstd / elhg)."""
import json, sys
args = [a for a in sys.argv[1:] if not a.startswith("--")]
chunk = 100
if "--chunk" in sys.argv: chunk = int(sys.argv[sys.argv.index("--chunk") + 1]); args = [a for a in args if a != str(chunk)]
out = args[0]
n = [int(x) for x in args[1:5]] if len(args) >= 5 else [2000, 1000, 2000, 1000]
decks = (("ww", "decks/Wellwisher Elves/Wellwisher Elves.cod", "decks/Wellwisher Elves/Wellwisher Elves.profile.json", 5, n[0], n[1]),
         ("el", "decks/Elves/Elves.cod", "decks/Elves/Elves.profile.json", None, n[2], n[3]))
arms = (("off", {"MTG_ELVES_CAST_ORDER": False, "MTG_ELVES_SINK_LAST": False}),
        ("on", {"MTG_ELVES_CAST_ORDER": True, "MTG_ELVES_SINK_LAST": False}),
        ("both", {"MTG_ELVES_CAST_ORDER": True, "MTG_ELVES_SINK_LAST": True}))
jobs = []
# Expensive blocks first (Wellwisher 2HG), so the cheap ones backfill the tail.
blocks = []
for tag, deck, prof, depth, nstd, nhg in decks:
    blocks.append((tag, "hg", deck, prof, depth, 9432001, nhg))
    blocks.append((tag, "std", deck, prof, depth, 9431001, nstd))
blocks.sort(key=lambda b: (b[0] != "ww", b[1] != "hg"))
for tag, fmt, deck, prof, depth, base, g in blocks:
    for c0 in range(0, g, chunk):
        cn = min(chunk, g - c0)
        for arm, flags in arms:
            j = {"name": f"{arm}.{tag}{fmt}", "deck": deck, "profile": prof, "games": cn, "seed": base + c0,
                 "game_index": c0, "flags": dict(flags)}
            if depth is not None:   # decks/Elves: its value_play block LOCKS d6 b20 (an explicit depth is an error)
                j["depth"] = depth; j["budget_ms"] = 20
            if fmt == "hg":
                j["starting_life"] = 30; j["opponent_heads"] = 2
            jobs.append(j)
json.dump({"jobs": jobs}, open(out, "w"), indent=1)
print(len(jobs), "jobs", sum(j["games"] for j in jobs), "games")
