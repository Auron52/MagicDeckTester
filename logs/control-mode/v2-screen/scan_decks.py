"""Per gauntlet deck: every card (main + side) that is or can make / become / steal a creature, from cards.json."""
import json, os, re, sys
W = "/workspaces/MagicDeckTester/.claude/worktrees/control-mode"
sys.path.insert(0, os.path.join(W, "scripts"))
from pathlib import Path
from analyze_deck import LoadDeckCounts
cards = {c["name"]: c for c in json.load(open(sys.argv[1]))["cards"]}
bdir = os.path.join(W, "logs/control-mode/baseline40-v2")
CRE = re.compile(r"creature|token|becomes? a|gain control|crew|living|replenish|return .* from .* graveyard .* battlefield", re.I)
out = {}
for fn in sorted(os.listdir(bdir)):
    if not fn.endswith(".json"):
        continue
    t = json.load(open(os.path.join(bdir, fn)))
    df = os.path.join(W, t["deck_file"])
    names = {}
    for board in ("main", "side"):
        try:
            for n, c in LoadDeckCounts(Path(df), board=board).items():
                names[n] = names.get(n, "") + board[0]
        except Exception as ex:
            pass
    creat, mention, missing = [], [], []
    for n, b in names.items():
        c = cards.get(n)
        if c is None:
            missing.append(n); continue
        ty = c.get("types") or []
        if "Creature" in ty or "Vehicle" in (c.get("subtypes") or []):
            creat.append(n + "(" + b + ")"); continue
        txt = (c.get("oracle_text") or "") + " " + json.dumps(c.get("parameters") or {})
        if CRE.search(txt):
            mention.append(n + "(" + b + ")")
    out[t["deck"]] = {"file": t["deck_file"], "creatures": creat, "mentions": mention, "missing": missing}
for d, r in out.items():
    print("%-16s creatures %2d  mentions %2d  missing %d  %s" % (d, len(r["creatures"]), len(r["mentions"]), len(r["missing"]), r["file"]))
json.dump(out, open(sys.argv[2], "w"), indent=1)
