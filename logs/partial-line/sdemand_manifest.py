#!/usr/bin/env python3
"""Search-informed demand A/B (docs/design/search-informed-demand-2026-12-26.md): ONE pooled manifest, every arm a
per-job heurarm "flags" override over the same decks and seeds. Run the batch with MTG_NC_SEARCH=1 (every arm).
Arms: base (rungs kept, no demand), d (MTG_SEARCH_DEMAND), r (MTG_SEARCH_DEMAND_RETIRE), rd (both).
Job names: <deck>__<arm>_s<seed>.
usage: sdemand_manifest.py OUT GAMES SEED ARMS(e.g. base,d,r,rd) deck,deck,...  [GAME_INDEX0]"""
import json, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import deck_registry  # noqa: E402

ARMS = {"base": {}, "d": {"MTG_SEARCH_DEMAND": True}, "r": {"MTG_SEARCH_DEMAND_RETIRE": True},
        "rd": {"MTG_SEARCH_DEMAND": True, "MTG_SEARCH_DEMAND_RETIRE": True}}


def main():
    out, games, seed = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    arms = sys.argv[4].split(",")
    decks = sys.argv[5].split(",")
    gi0 = int(sys.argv[6]) if len(sys.argv) > 6 else 0
    d = deck_registry.discover(os.path.join(ROOT, "decks"))
    jobs = []
    for k in decks:
        for arm in arms:
            j = {"name": "%s__%s_s%d" % (k, arm, seed), "deck": os.path.relpath(d[k].deck_file, ROOT), "games": games,
                 "seed": seed + gi0, "game_index": gi0}
            if os.path.exists(d[k].profile):
                j["profile"] = os.path.relpath(d[k].profile, ROOT)
            if ARMS[arm]:
                j["flags"] = dict(ARMS[arm])
            jobs.append(j)
    json.dump({"jobs": jobs}, open(out, "w"), indent=1)
    print(len(jobs), "jobs,", sum(j["games"] for j in jobs), "games")


main()
