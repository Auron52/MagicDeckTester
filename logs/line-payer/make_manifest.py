#!/usr/bin/env python3
"""Step-0 probe corpus manifest: one pooled mtg --batch over the census decks (seed base 7310001, shipped profiles)."""
import json, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import deck_registry
DECKS = ("stompy_surprise five_colour bruna elves shades walls accomplished_alchemist nivmizzetcombo selesnya_lifegain "
         "unpredictable_cyclone maze_s_end jumbo_cactuar sea_creatures").split()
def main():
    out, games = sys.argv[1], int(sys.argv[2])
    only = sys.argv[3].split(",") if len(sys.argv) > 3 else DECKS
    d = deck_registry.discover(os.path.join(ROOT, "decks"))
    jobs = []
    for k in only:
        j = {"name": k, "deck": os.path.relpath(d[k].deck_file, ROOT), "games": games, "seed": 7310001}
        if os.path.exists(d[k].profile):
            j["profile"] = os.path.relpath(d[k].profile, ROOT)
        jobs.append(j)
    json.dump({"jobs": jobs}, open(out, "w"), indent=1)
main()
