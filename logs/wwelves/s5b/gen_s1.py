#!/usr/bin/env python3
"""gen_s1.py <out.json> [--flag MTG_X] <cells...>: one job per (oracle-faster game, cell[, arm]). cell = d<D>b<B>.
With --flag, every cell gets BOTH arms (off / on) via the manifest's per-job heurarm "flags"."""
import json, sys
DECK = "decks/Wellwisher Elves/Wellwisher Elves.cod"
PROF = "decks/Wellwisher Elves/Wellwisher Elves.profile.json"
STD = [199, 261, 263, 397, 545]
HG = [1, 36, 65, 82, 125, 316]
args = sys.argv[1:]
out = args.pop(0)
flag = None
if args and args[0] == "--flag":
    args.pop(0); flag = args.pop(0)
cells = args
jobs = []
arms = [(None, False)] if flag is None else [("off", False), ("on", True)]
for cell in cells:
    d, b = cell[1:].split("b")
    for arm, val in arms:
        for fmt, gis, base in (("std", STD, 9401001), ("hg", HG, 9402001)):
            for gi in gis:
                nm = f"{fmt}.{cell}.g{gi}" + (f".{arm}" if arm else "")
                j = {"name": nm, "deck": DECK, "profile": PROF, "games": 1,
                     "seed": base + gi, "game_index": gi, "depth": int(d), "budget_ms": int(b)}
                if flag: j["flags"] = {flag: val}
                if fmt == "hg":
                    j["starting_life"] = 30; j["opponent_heads"] = 2
                jobs.append(j)
json.dump({"jobs": jobs}, open(out, "w"), indent=1)
print(len(jobs), "jobs")
