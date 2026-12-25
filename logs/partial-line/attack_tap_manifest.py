#!/usr/bin/env python3
"""Attack-tap measurement manifest (logs/partial-line/attack-tap-report.md): ONE pooled mtg --batch holding both arms
of every dork deck in the suite, paired by (seed, game_index). Arm `base` = shipped play; arm `probe` = the same games
with the heurarm lever MTG_ATTACK_TAP_PROBE on (a measurement arm, never a play setting). Depth / budget are omitted,
so each deck plays at its shipped play settings (the profile's value_play, else the built-in default). Run the batch
with MTG_ATTACK_TAP_DIAG=1 for the per-game counts.
usage: attack_tap_manifest.py OUT GAMES SEED [suite_key,...]"""
import json, os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
# Every suite deck holding a creature with a mana ability (cards.json: a Creature with `produces` or the mana_dork
# template), most first.
DECKS = ("stompy selesnyav2 boars elves wwelves fivecolour alchemist bruna walls morph mirrorwing jumbo antilife "
         "melira snow greenstompy elementals angels").split()

def suite_maps():
    src = open(os.path.join(ROOT, "test", "regression_cases.sh")).read()
    out = []
    for name in ("DECK_FILE", "DECK_PROF"):
        m = re.search(r"declare -A %s=\((.*?)\n\)" % name, src, re.S)
        out.append({k: v for k, _, v in re.findall(r'^\s*\[(\w+)\]=("?)(.+?)\2\s*$', m.group(1), re.M)})
    return out

def main():
    out, games, seed = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    only = sys.argv[4].split(",") if len(sys.argv) > 4 else DECKS
    files, profs = suite_maps()
    jobs = []
    for k in only:
        for arm in ("base", "probe"):
            j = {"name": "%s_%s" % (k, arm), "deck": files[k], "games": games, "seed": seed, "game_index": 0}
            if k in profs and os.path.exists(os.path.join(ROOT, profs[k])):
                j["profile"] = profs[k]
            if arm == "probe":
                j["flags"] = {"MTG_ATTACK_TAP_PROBE": True}
            jobs.append(j)
    json.dump({"jobs": jobs}, open(out, "w"), indent=1)

main()
