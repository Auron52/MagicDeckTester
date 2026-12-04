#!/usr/bin/env python3
"""usage: cells.py <deck> [nshow]: moved cells, first differing attack/block line (v4 vs new), dK."""
import json, os, sys
from collections import defaultdict
D = "/workspaces/MagicDeckTester/build/scratch/ctrl-keyword-audit/census"
deck = sys.argv[1]; nshow = int(sys.argv[2]) if len(sys.argv) > 2 else 15
def lines(tag):
    g = defaultdict(list)
    for h in "AB":
        for l in open(os.path.join(D, "run_%s_%s/batch.err" % (tag, h)), errors="replace"):
            if l.startswith("[ctrl-inject] ") and ('"job":"%s__' % deck) in l and ('"phase":"attack"' in l or '"phase":"block"' in l):
                r = json.loads(l[14:]); g[(r["job"], r["gi"])].append(r)
    return g
def wins(tag):
    o = {}
    for h in "AB":
        d = os.path.join(D, "run_%s_%s" % (tag, h))
        for fn in os.listdir(d):
            if fn.endswith(".wins") and fn.startswith(deck + "__"):
                for l in open(os.path.join(d, fn)):
                    p = l.split(); o[(fn[:-5], int(p[0]))] = (int(p[1]), p[2])
    return o
la, lb, wa, wb = lines("v4"), lines("new"), wins("v4"), wins("new")
def sig(r):
    return (r["phase"], r["round"], tuple(r.get("plan") or []) if r["phase"] == "block" else (r.get("rule_mask"), tuple(r.get("declared") or []), tuple(r.get("cands") or [])))
seen = set(); n = 0
for k in sorted(set(wa) & set(wb), key=lambda k: (k[1], k[0])):
    if wa[k][1] == wb[k][1]: continue
    c = (k[1], wa[k][1], wb[k][1])
    if c in seen: continue
    seen.add(c)
    kr = lambda t: t if t > 0 else 16
    print("\n%s gi %d  turn v4 %d new %d  dK %+d" % (k[0], k[1], wa[k][0], wb[k][0], kr(wb[k][0]) - kr(wa[k][0])))
    for x, y in zip(la.get(k, []), lb.get(k, [])):
        if sig(x) != sig(y):
            for t, r in (("v4 ", x), ("new", y)):
                print("  %s r%d %s" % (t, r["round"], json.dumps({kk: r.get(kk) for kk in ("phase", "cands", "rule_mask", "threat_mask", "declared", "plan", "multi")})))
            break
    else:
        print("  (no differing attack/block line)")
    n += 1
    if n >= nshow: break
