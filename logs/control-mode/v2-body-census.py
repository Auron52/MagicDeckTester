"""Body census of a ctrl-schedule-v1 document (v2 prep): effects per game, body effects per game by injection round.
usage: python3 body_census.py <schedule.json> [<schedule-without-bodies.json>]"""
import json
import re
import sys
from collections import Counter, defaultdict

sch = json.load(open(sys.argv[1]))
games = sch["games"]
n = len(games)
eff = [g.get("effects", []) for g in games]
tot = sum(len(e) for e in eff)
print("games %d, effects %d (%.2f per game), W mean %.3f" % (
    n, tot, tot / n, sum(g["w"] for g in games) / n if all("w" in g for g in games) else float("nan")))
kinds = Counter(e["kind"] for es in eff for e in es)
print("by kind:", dict(kinds))
bodies = [[e for e in es if e["spec"].startswith("body:")] for es in eff]
nb = sum(len(b) for b in bodies)
print("body effects %d (%.2f per game); games with >=1 body %d" % (nb, nb / n, sum(1 for b in bodies if b)))
print("body effects by card:", dict(Counter(e["card"] for b in bodies for e in b)))
# bodies alive per injection round (spec body:lo-hi:P/T...), per game, and their total toughness
alive = defaultdict(list)
tough = defaultdict(list)
for b in bodies:
    cnt = Counter()
    tt = Counter()
    for e in b:
        m = re.match(r"body:(\d+)(?:-(\d+))?:(\d+)/(\d+)", e["spec"])
        lo, hi = int(m.group(1)), int(m.group(2) or m.group(1))
        for t in range(lo, min(hi, 15) + 1):
            cnt[t] += 1
            tt[t] += int(m.group(4))
    for t in range(1, 16):
        alive[t].append(cnt[t])
        tough[t].append(tt[t])
print("injection round: mean bodies out / games with >=1 / max / mean total toughness")
for t in range(1, 16):
    a = alive[t]
    if any(a):
        print("  r%-2d %.2f  %3d  %d  %.2f" % (t, sum(a) / n, sum(1 for x in a if x), max(a), sum(tough[t]) / n))
first = [min(int(re.match(r"body:(\d+)", e["spec"]).group(1)) for e in b) for b in bodies if b]
if first:
    print("first body round: mean %.2f, distribution %s" % (sum(first) / len(first), dict(sorted(Counter(first).items()))))
if len(sys.argv) > 2:
    o = json.load(open(sys.argv[2]))
    ot = sum(len(g.get("effects", [])) for g in o["games"])
    print("without bodies: %d effects (%.2f per game)" % (ot, ot / len(o["games"])))
