#!/usr/bin/env python3
"""Per-deck tables for the report: arm-P verdicts (judged.json) joined with the exposure census (census.json)."""
import collections, json, sys
j = json.load(open(sys.argv[1]))
cen = json.load(open(sys.argv[2]))
deck = lambda p: p.split("/")[1] if not p.startswith("references/suboptimal/") else "suboptimal/" + p.split("/")[2]
refs = collections.Counter(deck(r["path"]) for r in j["refs"])
paid = collections.Counter(); multi = collections.Counter(); exp = collections.defaultdict(collections.Counter)
for t in cen:
    d = deck(t["path"])
    if t["ncommits"] >= 1: paid[d] += 1
    if t["ncommits"] >= 2: multi[d] += 1
    for c in {s["class"] for s in t["steps"]}:
        exp[d][c] += 1
ex = collections.Counter(); diff = collections.Counter(); verd = collections.defaultdict(collections.Counter)
for x in j["judged"]:
    if x["arm"] != "p": continue
    d = deck(x["path"]); ex[d] += 1
    if x.get("paid_diff"): diff[d] += 1
    verd[d][x["verdict"]] += 1
cls = ["0a", "0b", "1", "2", "3"]
print("| deck | refs | paid turns | turns tested in P | P paid differently | strand | resource | cost | better | turns >=2 commits | exposed 0a | 0b | 1 | 2 | 3 |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
tot = collections.Counter()
for d in sorted(refs):
    row = [refs[d], paid[d], ex[d], diff[d], verd[d]["strand"], verd[d]["resource"], verd[d]["cost"], verd[d]["better"], multi[d]] + [exp[d][c] for c in cls]
    for k, v in enumerate(row): tot[k] += v
    print(f"| {d} | " + " | ".join(str(v) for v in row) + " |")
print("| **ALL** | " + " | ".join(f"**{tot[k]}**" for k in range(len(tot))) + " |")
