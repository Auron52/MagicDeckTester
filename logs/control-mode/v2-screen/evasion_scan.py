"""Per gauntlet deck: creature cards (main + side) and their evasion; decks whose EVERY creature our bodies can never block."""
import json, os, re, sys
W = "/workspaces/MagicDeckTester/.claude/worktrees/control-mode"
sys.path.insert(0, os.path.join(W, "scripts"))
from pathlib import Path
from analyze_deck import LoadDeckCounts
cards = {c["name"]: c for c in json.load(open(sys.argv[1]))["cards"]}
scan = json.load(open(os.path.join(W, "logs/control-mode/v2-screen/deck_scan.json")))
EVK = {"Flying", "Shadow", "Unblockable", "Fear", "Intimidate", "Horsemanship"}
def evasion(c):
    kws = set(c.get("keywords") or [])
    p = c.get("parameters") or {}
    ev = sorted(kws & EVK)
    if p.get("unblockable") or p.get("cant_be_blocked"):
        ev.append("unblockable(param)")
    if re.search(r"can't be blocked\.", c.get("oracle_text") or "", re.I) and not ev:
        ev.append("oracle-unblockable(unmodelled?)")
    return ev
rows = {}
for d, r in scan.items():
    cre = [x.rsplit("(", 1)[0] for x in r["creatures"]]
    ev = {n: evasion(cards[n]) for n in cre}
    ground = [n for n, e in ev.items() if not [x for x in e if "unmodelled" not in x]]
    rows[d] = {"creatures": ev, "ground": ground, "mentions": r["mentions"]}
    if len(ground) <= 1 and cre:
        print("%-14s ground %d/%d  %s | mentions %s" % (d, len(ground), len(cre), ev, r["mentions"]))
json.dump(rows, open(os.path.join(W, "logs/control-mode/v2-screen/evasion_scan.json"), "w"), indent=1)
