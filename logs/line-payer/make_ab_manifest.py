#!/usr/bin/env python3
"""Step-1b held-out A/B manifest: one pooled mtg --batch per arm over the decks the probe shows move plus low-traffic
controls, at each deck's SHIPPED play settings (depth / budget omitted -> the profile's value_play or the built-in d5
default; the batch's [play] stderr line records them). Seed blocks are disjoint from the tiers (smoke 1001, regression
3003, overnight 4004-7007) and from the probe corpus (7310001).
usage: make_ab_manifest.py OUT GAMES SEED[,SEED...] [deck,deck,...]"""
import json, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import deck_registry
DECKS = ("nivmizzetcombo bruna stompy_surprise five_colour accomplished_alchemist elves selesnya_lifegain shades walls "
         "maze_s_end jumbo_cactuar unpredictable_cyclone sea_creatures hinata burn").split()
def main():
    out, games = sys.argv[1], int(sys.argv[2])
    seeds = [int(x) for x in sys.argv[3].split(",")]
    only = sys.argv[4].split(",") if len(sys.argv) > 4 else DECKS
    d = deck_registry.discover(os.path.join(ROOT, "decks"))
    jobs = []
    for seed in seeds:
        for k in only:
            j = {"name": "%s_s%d" % (k, seed), "deck": os.path.relpath(d[k].deck_file, ROOT), "games": games,
                 "seed": seed, "game_index": 0}
            if os.path.exists(d[k].profile):
                j["profile"] = os.path.relpath(d[k].profile, ROOT)
            jobs.append(j)
    json.dump({"jobs": jobs}, open(out, "w"), indent=1)
main()
