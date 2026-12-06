#!/usr/bin/env python3
"""gen_ab2.py <out.json> [ww_std ww_hg el_std el_hg] [--chunk N] [--std-base B] [--hg-base B]: held-out paired A/B of the
USER-reviewed Elves cast order in ONE pooled batch, arms INNERMOST.
Arms for AB4 (engine pay check, MTG_ELVES_ENGINE_PAY default ON in list/listV; every arm carries the engine's MTG_HASTE_DORK_X_POTENTIAL fix unless named nf):
  off    the shipped generic order                    (MTG_ELVES_CAST_ORDER 0)
  list   the USER-reviewed list                       (MTG_ELVES_CAST_ORDER 1)
  listV  decks/Elves only: the list with the Visionary hoisted first (MTG_ELVES_ORDER_VIS_FIRST 1; a PROPOSAL)
  offNF  decks/Elves only: the generic order WITHOUT the X-potential fix (attribution of the engine fix)
Wellwisher Elves at d5 b20; decks/Elves at its profile's play setting. 2HG = starting_life 30 + opponent_heads 2.
Default seeds: std 9441001 + gi, 2HG 9442001 + gi."""
import json, sys
argv = sys.argv[1:]
def opt(name, dflt):
    if name in argv:
        i = argv.index(name); v = argv[i + 1]; del argv[i:i + 2]; return int(v)
    return dflt
chunk = opt("--chunk", 100); sb = opt("--std-base", 9441001); hb = opt("--hg-base", 9442001)
out = argv[0]
n = [int(x) for x in argv[1:5]] if len(argv) >= 5 else [2000, 1000, 2000, 1000]
decks = (("ww", "decks/Wellwisher Elves/Wellwisher Elves.cod", "decks/Wellwisher Elves/Wellwisher Elves.profile.json", 5, n[0], n[1]),
         ("el", "decks/Elves/Elves.cod", "decks/Elves/Elves.profile.json", None, n[2], n[3]))
A = {"off": {"MTG_ELVES_CAST_ORDER": False}, "list": {"MTG_ELVES_CAST_ORDER": True},
     "listV": {"MTG_ELVES_CAST_ORDER": True, "MTG_ELVES_ORDER_VIS_FIRST": True},
     "offNF": {"MTG_ELVES_CAST_ORDER": False, "MTG_HASTE_DORK_X_POTENTIAL": False},
     "listM": {"MTG_ELVES_CAST_ORDER": True, "MTG_ELVES_ENGINE_PAY": False},
     "listX": {"MTG_ELVES_CAST_ORDER": True, "MTG_ELVES_ORDER_XROADS_LATE": True},
     "listVX": {"MTG_ELVES_CAST_ORDER": True, "MTG_ELVES_ORDER_VIS_FIRST": True, "MTG_ELVES_ORDER_XROADS_LATE": True}}
ARMS = {"ww": (), "el": ("off", "listX", "listVX")}
blocks = []
for tag, deck, prof, depth, nstd, nhg in decks:
    blocks.append((tag, "hg", deck, prof, depth, hb, nhg))
    blocks.append((tag, "std", deck, prof, depth, sb, nstd))
blocks.sort(key=lambda b: (b[0] != "ww", b[1] != "hg"))
jobs = []
for tag, fmt, deck, prof, depth, base, g in blocks:
    for c0 in range(0, g, chunk):
        cn = min(chunk, g - c0)
        for arm in ARMS[tag]:
            j = {"name": f"{arm}.{tag}{fmt}", "deck": deck, "profile": prof, "games": cn, "seed": base + c0,
                 "game_index": c0, "flags": dict(A[arm])}
            if depth is not None:
                j["depth"] = depth; j["budget_ms"] = 20
            if fmt == "hg":
                j["starting_life"] = 30; j["opponent_heads"] = 2
            jobs.append(j)
json.dump({"jobs": jobs}, open(out, "w"), indent=1)
print(len(jobs), "jobs", sum(j["games"] for j in jobs), "games")
