#!/usr/bin/env python3
"""Life-release A/B: ONE pooled manifest, both arms per deck on the same seeds. Arm "base" pins the life release OFF
(per-job flags override, ai/HeuristicArm.h LINE_PAYER_LIFE); arm "life" is the default (ON). Job names
<deck>__<arm>_s<seed> (arms_compare.py's format).
usage: make_ab_manifest.py OUT SEED deck:games[,deck:games...]"""
import json, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import deck_registry
out, seed = sys.argv[1], int(sys.argv[2])
d = deck_registry.discover(os.path.join(ROOT, "decks"))
jobs = []
for spec in sys.argv[3].split(","):
    k, g = spec.split(":")
    for arm, flags in (("base", {"MTG_LINE_PAYER_LIFE": False}), ("life", {})):
        j = {"name": "%s__%s_s%d" % (k, arm, seed), "deck": os.path.relpath(d[k].deck_file, ROOT), "games": int(g),
             "seed": seed, "game_index": 0}
        if os.path.exists(d[k].profile):
            j["profile"] = os.path.relpath(d[k].profile, ROOT)
        if flags:
            j["flags"] = flags
        jobs.append(j)
json.dump({"jobs": jobs}, open(out, "w"), indent=1)
print(len(jobs), "jobs")
