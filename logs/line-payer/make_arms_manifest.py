#!/usr/bin/env python3
"""Step-1c rung-deletion A/B: ONE pooled manifest, every arm a per-job "flags" override (ai/HeuristicArm.h levers) over
the same decks and seeds, so the base and each one-rung-removed arm share one batch and one tail. Run the batch with
MTG_LINE_PAYER=1 (both arms). Job names: <deck>__<arm>_s<seed>.
usage: make_arms_manifest.py OUT GAMES SEED 'arm=FLAG,FLAG;arm2=FLAG' [deck,deck,...]   (FLAG = env name, set false)"""
import json, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import deck_registry
DECKS = ("nivmizzetcombo bruna stompy_surprise five_colour accomplished_alchemist elves selesnya_lifegain shades walls "
         "maze_s_end jumbo_cactuar unpredictable_cyclone sea_creatures hinata burn").split()
def main():
    out, games, seed = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    arms = {"base": []}
    for spec in sys.argv[4].split(";"):
        name, flags = spec.split("=")
        arms[name] = [f for f in flags.split(",") if f]
    only = sys.argv[5].split(",") if len(sys.argv) > 5 else DECKS
    d = deck_registry.discover(os.path.join(ROOT, "decks"))
    jobs = []
    for k in only:
        for arm, flags in arms.items():
            j = {"name": "%s__%s_s%d" % (k, arm, seed), "deck": os.path.relpath(d[k].deck_file, ROOT), "games": games,
                 "seed": seed, "game_index": 0}
            if os.path.exists(d[k].profile):
                j["profile"] = os.path.relpath(d[k].profile, ROOT)
            if flags:
                j["flags"] = {f: False for f in flags}
            jobs.append(j)
    json.dump({"jobs": jobs}, open(out, "w"), indent=1)
main()
