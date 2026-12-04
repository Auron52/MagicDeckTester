#!/usr/bin/env python3
"""Attribution of the census movement: on every moved cell (v4 digest != new digest), the BASE arm (gang blocks +
rampage fix, no audit; run_base) says which change moved it: base == v4 -> the AUDIT; base == new -> the BASE
(gang/rampage); neither -> both. dK split: audit = new - base, base part = base - v4. Clusters = distinct
(gi, v4, base, new) digest triples. Writes attrib.txt / attrib.json."""
import json, math, os, sys
from collections import defaultdict, Counter
D = "/workspaces/MagicDeckTester/build/scratch/ctrl-keyword-audit/census"
sys.path.insert(0, "/workspaces/MagicDeckTester/.claude/worktrees/ctrl-keyword-audit/scripts")
import control_gauntlet as cg  # noqa: E402
UNWON = 16
def wins(dirs):
    w = {}
    for d in dirs:
        for fn in os.listdir(d):
            if fn.endswith(".wins"):
                w.setdefault(fn[:-5], {}).update(cg.read_wins(os.path.join(d, fn)))
    return w
v4 = wins([D + "/run_v4_A", D + "/run_v4_B"]); new = wins([D + "/run_new_A", D + "/run_new_B"]); base = wins([D + "/run_base"])
meta = json.load(open(D + "/cells/meta.json"))["jobs"]
out = []
def p(*a):
    s = " ".join(str(x) for x in a); out.append(s); print(s)
per = defaultdict(lambda: {"cells": 0, "moved": 0, "cls": Counter(), "audit": defaultdict(list), "basep": defaultdict(list), "missing": 0})
for job, m in meta.items():
    dk = m["deck"]
    for gi in m["gis"]:
        a, b = v4.get(job, {}).get(gi), new.get(job, {}).get(gi)
        if a is None or b is None:
            continue
        s = per[dk]; s["cells"] += 1
        kr = lambda w: cg.kill_round(w[0], m["cap"]) or UNWON
        if a[1] == b[1]:
            s["audit"][("u", gi, a[1])].append(0); s["basep"][("u", gi, a[1])].append(0)
            continue
        s["moved"] += 1
        c = base.get(job, {}).get(gi)
        if c is None:
            s["missing"] += 1; continue
        cls = "audit" if c[1] == a[1] else "base" if c[1] == b[1] else "both"
        s["cls"][cls] += 1
        key = (gi, a[1], c[1], b[1])
        s["audit"][key].append(kr(b) - kr(c)); s["basep"][key].append(kr(c) - kr(a))
def cl(groups):
    N = sum(len(v) for v in groups.values())
    mean = sum(sum(v) for v in groups.values()) / N
    var = sum((sum(v) - len(v) * mean) ** 2 for v in groups.values()) * len(groups) / max(1, len(groups) - 1) / N ** 2
    return mean, math.sqrt(var)
p("ATTRIBUTION (moved cells re-played by the BASE binary: gang blocks + rampage, no audit; v4 cards.json)")
p("%-13s %6s %6s %6s %6s %6s %5s %20s %20s" % ("deck", "cells", "moved", "audit", "base", "both", "miss", "dK audit (clu se)", "dK base (clu se)"))
js = {}
for dk in sorted(per):
    s = per[dk]
    ma, sa = cl(s["audit"]); mb, sb = cl(s["basep"])
    p("%-13s %6d %6d %6d %6d %6d %5d %+9.3f (%.3f)   %+9.3f (%.3f)" % (dk, s["cells"], s["moved"], s["cls"]["audit"], s["cls"]["base"], s["cls"]["both"], s["missing"], ma, sa, mb, sb))
    js[dk] = {"cells": s["cells"], "moved": s["moved"], "cls": dict(s["cls"]), "missing": s["missing"], "dK_audit": ma, "se_audit": sa, "dK_base": mb, "se_base": sb}
json.dump(js, open(D + "/attrib.json", "w"), indent=1)
open(D + "/attrib.txt", "w").write("\n".join(out) + "\n")
