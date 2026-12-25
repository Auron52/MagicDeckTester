#!/usr/bin/env python3
"""Attack-release A/B (logs/line-payer/attack-pay-report.md): ONE pooled mtg --batch, both arms of every deck, paired by
(seed, game_index). Arm `base` = MTG_LINE_PAYER_ATTACK off (the payer's own payment); arm `rel` = on (the default).
Depth / budget omitted: each deck plays at its shipped play setting. Job names: <deck>__<arm>_s<seed>.
usage: attack_pay_manifest.py OUT GAMES SEED [suite_key,...]"""
import json, os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
# The 18 suite decks holding a creature mana source (logs/partial-line/attack_tap_manifest.py) + four without one.
DECKS = ("stompy selesnyav2 boars elves wwelves fivecolour alchemist bruna walls morph mirrorwing jumbo antilife "
         "melira snow greenstompy elementals angels burn hinata merfolk goblins").split()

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
        for arm in ("base", "rel"):
            j = {"name": "%s__%s_s%d" % (k, arm, seed), "deck": files[k], "games": games, "seed": seed, "game_index": 0}
            if k in profs and os.path.exists(os.path.join(ROOT, profs[k])):
                j["profile"] = profs[k]
            j["flags"] = {"MTG_LINE_PAYER_ATTACK": arm == "rel"}
            jobs.append(j)
    json.dump({"jobs": jobs}, open(out, "w"), indent=1)

main()
