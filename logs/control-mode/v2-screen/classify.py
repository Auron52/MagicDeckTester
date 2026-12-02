"""The per-deck attack class (control_replay.deck_attack_class) for every gauntlet deck, with the notes."""
import sys, json, os
sys.path.insert(0, "/workspaces/MagicDeckTester/.claude/worktrees/control-mode/scripts")
import control_replay as cr
cards = {c["name"]: c for c in json.load(open(sys.argv[1]))["cards"]}
bd = os.path.join(cr.ROOT, "logs/control-mode/baseline40-v2")
from collections import Counter
cnt = Counter()
out = {}
for fn in sorted(os.listdir(bd)):
    if not fn.endswith(".json"):
        continue
    t = json.load(open(os.path.join(bd, fn)))
    cls, notes = cr.deck_attack_class(os.path.join(cr.ROOT, t["deck_file"]), cards)
    cnt[cls] += 1
    out[t["deck"]] = {"class": cls, "notes": notes, "deck_file": t["deck_file"]}
    print("%-16s %-12s %s" % (t["deck"], cls, notes if cls != "ground" else notes[-1]))
print(dict(cnt))
if len(sys.argv) > 2:
    json.dump(out, open(sys.argv[2], "w"), indent=1)
