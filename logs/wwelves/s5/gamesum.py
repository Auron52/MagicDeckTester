#!/usr/bin/env python3
"""gamesum.py <game.json>: one line per turn -- draws, actions, opp life, hand/board at end."""
import json, sys
g = json.load(open(sys.argv[1]))
print("open:", [c["cardName"] for c in g["openingHand"]], "| mull:", g.get("mulliganSequence"), "| result:", g.get("result"))
cur = None
for t in g["turns"]:
    tn = t.get("turn"); b = t.get("boardAfter", {})
    acts = [f'{a.get("type","?")[:4]}:{a.get("cardName","")}' + (f'({a["manaPaid"]})' if a.get("manaPaid") else "")
            for a in t.get("actions", [])]
    if acts:
        print(f"T{tn} {t.get('phase','')}: " + ", ".join(acts))
    cur = (tn, b)
    last = t
    if t is g["turns"][-1] or g["turns"][g["turns"].index(t)+1].get("turn") != tn:
        bf = b.get("battlefield", [])
        lands = sum(1 for p in bf if p.get("isLand")); cre = [p["cardName"] for p in bf if not p.get("isLand")]
        print(f"   end T{tn}: oppLife={b.get('opponentLife')} lands={lands} perms={cre} hand={len(b.get('hand',[]))}")
