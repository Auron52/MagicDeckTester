#!/usr/bin/env python3
"""Control-mode keyword audit: list every gauntlet / EE card whose data says something is inert because the
opponent never blocks, plus every blocking-relevant keyword on a gauntlet card. Output: JSON + a text dump."""
import json
import re
import sys
from pathlib import Path

W = Path(sys.argv[1])
sys.path.insert(0, str(W / "scripts"))
from analyze_deck import LoadDeckCounts  # noqa: E402

cards = json.load(open(W / "src/cards/data/cards.json"))
cards = cards[list(cards.keys())[0]] if isinstance(cards, dict) and len(cards) == 1 else cards
by_name = {c["name"]: c for c in cards}

# gauntlet decks: regression_cases.sh DECK_FILE map
txt = (W / "test/regression_cases.sh").read_text()
m = re.search(r"declare -A DECK_FILE=\((.*?)\n\)", txt, re.S)
decks = {}
for line in m.group(1).splitlines():
    mm = re.match(r'\s*\[(\w+)\]=("?)(.+?)\2\s*$', line)
    if mm:
        decks[mm.group(1)] = mm.group(3)
decks["ee"] = "decks/Enchanted Evening/Enchanted Evening.cod"

card_decks = {}
for key, path in decks.items():
    p = W / path
    if not p.exists():
        print("missing deck", key, path, file=sys.stderr)
        continue
    names = set()
    for board in ("main", "side"):
        try:
            names |= set(LoadDeckCounts(p, board=board).keys())
        except Exception as e:  # noqa: BLE001
            print("parse", key, board, e, file=sys.stderr)
    for n in names:
        card_decks.setdefault(n, set()).add(key)

NOTE = re.compile(r"never block|inert vs the (passive|goldfish)|inert against the (passive|goldfish)|opponent never blocks"
                  r"|nothing blocks|no blocker|never blocks|goldfish opponent never|inert \(the (goldfish|passive)",
                  re.I)
KW = {"Fear", "Intimidate", "Shadow", "Horsemanship", "Landwalk", "Swampwalk", "Islandwalk", "Forestwalk",
      "Mountainwalk", "Plainswalk", "Regenerate", "Umbra armor", "Totem armor", "Jump", "Rampage", "Flanking",
      "Bushido", "Provoke", "Afflict", "Skulk", "Menace", "Protection", "Lure", "Banding", "Exalted", "Deathtouch",
      "First strike", "Double strike", "Indestructible", "Reach", "Flying", "Trample", "Lifelink"}
TEXT = re.compile(r"regenerat|must be blocked|blocks each combat|can't be blocked|can't block|blocked by|"
                  r"becomes blocked|whenever .{0,40}blocks|protection from|fear|intimidate|totem armor|umbra armor|"
                  r"lure|all creatures able to block|destroy|prevent all combat damage|damage that would be dealt",
                  re.I)

all_hits = []
gaunt = []
for c in cards:
    n = c["name"]
    ot = c.get("oracle_text", "")
    hit = bool(NOTE.search(ot))
    if hit:
        all_hits.append(n)
    if n not in card_decks:
        continue
    kws = [k for k in c.get("keywords", []) if k in KW or k.split(" ")[0] in KW]
    printed = ot.split("[", 1)[0]
    tx = sorted(set(x.group(0).lower() for x in TEXT.finditer(printed)))
    if hit or kws or tx:
        gaunt.append({"name": n, "decks": sorted(card_decks[n]), "note_hit": hit, "kws": c.get("keywords", []),
                      "text_hits": tx, "params": c.get("parameters", {}), "oracle": ot})
json.dump({"all_note_hits": all_hits, "gaunt": gaunt, "decks": decks}, open(sys.argv[2], "w"), indent=1)
print("note hits (all cards):", len(all_hits))
print("note hits in gauntlet:", sum(1 for g in gaunt if g["note_hit"]))
print("gauntlet cards with any flag:", len(gaunt))
