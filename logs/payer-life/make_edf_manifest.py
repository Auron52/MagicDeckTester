#!/usr/bin/env python3
"""EDF payer fixes (report section 9): ONE pooled manifest.
  * screen: the 51 suite decks but EDF x SCREEN_GAMES on SCREEN_SEED, arms base (both fixes off) and new (default);
  * A/B: eldrazi_displacer_flicker x AB_GAMES on AB_SEED, arms base / aura (A only) / cover (T only) / new (both).
Arms are per-job heurarm flags (ai/HeuristicArm.h PAINLESS_AURA_WILD_SPARE, TAPAHEAD_PAIN_COVER). Job names
<deck>__<arm>_s<seed> (arms_compare.py's format). Deck list = the payer-strands A/B's 51 decks (ab1.json).
usage: make_edf_manifest.py OUT DECKLIST_JSON SCREEN_SEED SCREEN_GAMES AB_SEED AB_GAMES"""
import json, os, sys
out, src, sseed, sgames, aseed, agames = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5]), int(sys.argv[6])
OFF = {"MTG_PAINLESS_AURA_WILD_SPARE": False, "MTG_TAPAHEAD_PAIN_COVER": False}
ARMS_AB = (("base", OFF), ("aura", {"MTG_TAPAHEAD_PAIN_COVER": False}), ("cover", {"MTG_PAINLESS_AURA_WILD_SPARE": False}), ("new", {}))
decks = json.load(open(src))["jobs"]
jobs = []
def job(d, arm, flags, seed, games):
    j = {k: v for k, v in d.items() if k not in ("name", "games", "seed", "flags")}
    j.update({"name": "%s__%s_s%d" % (d["name"], arm, seed), "games": games, "seed": seed, "game_index": 0})
    if flags:
        j["flags"] = flags
    return j
edf = None
for d in decks:
    if d["name"] == "eldrazi_displacer_flicker":
        edf = d
for d in decks:   # screen (EDF is measured by the A/B below; one seed per (deck, arm) keeps arms_compare's keys unique)
    if d is edf:
        continue
    for arm, flags in (("base", OFF), ("new", {})):
        jobs.append(job(d, arm, flags, sseed, sgames))
for arm, flags in ARMS_AB:   # EDF A/B
    jobs.append(job(edf, arm, flags, aseed, agames))
# heaviest first is the runner's business; keep EDF A/B jobs at the front so their long tail starts early
jobs = jobs[-4:] + jobs[:-4]
json.dump({"jobs": jobs}, open(out, "w"), indent=1)
print(len(jobs), "jobs", sum(j["games"] for j in jobs), "games")
