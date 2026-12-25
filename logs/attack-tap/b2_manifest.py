#!/usr/bin/env python3
"""B2 (paid-untapper cover) play-change A/B manifest (logs/attack-tap/b2-report.md): ONE pooled mtg --batch holding both
arms of every suite deck with a creature mana source (the attack-tap measurement's 18-deck list), paired by
(seed, game_index). Arm `base` = MTG_PAY_REFINE_UNTAP_COVER off (the full no-trade rule, i.e. 84b7734ad play); arm
`b2` = the fold on (default). Depth / budget are omitted, so each deck plays at its shipped play settings.
The three Wirewood Lodge decks (the only ones whose cover is nonzero) get LODGE_GAMES per arm; the rest GAMES (they are
byte-identical by construction and serve as that check).
usage: b2_manifest.py OUT GAMES LODGE_GAMES SEED [extra_flags_json]"""
import json, os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
DECKS = ("stompy selesnyav2 boars elves wwelves fivecolour alchemist bruna walls morph mirrorwing jumbo antilife "
         "melira snow greenstompy elementals angels").split()
LODGE = {"elves", "wwelves", "selesnyav2"}


def suite_maps():
    src = open(os.path.join(ROOT, "test", "regression_cases.sh")).read()
    out = []
    for name in ("DECK_FILE", "DECK_PROF"):
        m = re.search(r"declare -A %s=\((.*?)\n\)" % name, src, re.S)
        out.append({k: v for k, _, v in re.findall(r'^\s*\[(\w+)\]=("?)(.+?)\2\s*$', m.group(1), re.M)})
    return out


def main():
    out, games, lodge_games, seed = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
    extra = json.loads(sys.argv[5]) if len(sys.argv) > 5 else {}
    only = os.environ.get("B2_DECKS", "").split(",") if os.environ.get("B2_DECKS") else DECKS
    files, profs = suite_maps()
    jobs = []
    for k in only:
        n = lodge_games if k in LODGE else games
        if n <= 0:
            continue
        for arm in ("base", "b2"):
            j = {"name": "%s_%s" % (k, arm), "deck": os.path.join(ROOT, files[k]), "games": n, "seed": seed,
                 "game_index": 0}
            if k in profs and os.path.exists(os.path.join(ROOT, profs[k])):
                j["profile"] = os.path.join(ROOT, profs[k])
            flags = dict(extra)
            flags["MTG_PAY_REFINE_UNTAP_COVER"] = (arm == "b2")
            j["flags"] = flags
            jobs.append(j)
    json.dump({"jobs": jobs}, open(out, "w"), indent=1)


main()
