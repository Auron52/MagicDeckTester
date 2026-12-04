#!/usr/bin/env python3
"""census_priced.py <census.tsv> [seed]: per decision row, priced ns (workctr prices) vs wall_us; plus totals."""
import sys
P = dict(w_step_c=21426, w_step_f=21426, w_greedy=569, w_enum=18455, w_plans=2866, w_odo=511, w_apply=8097,
         w_pay=2561, w_simkey=3749, w_plan_emit=10000, w_dead_x=21426)
hdr = None; tot = {k: 0 for k in P}; tw = 0; tu = 0
seed = sys.argv[2] if len(sys.argv) > 2 else None
print("turn root units wall_s priced_s ratio  top-kinds")
for l in open(sys.argv[1]):
    if l.startswith("#"): continue
    f = l.rstrip("\n").split("\t")
    if hdr is None: hdr = f; continue
    r = dict(zip(hdr, f))
    if seed and r["seed"] != seed: continue
    pr = {k: float(r.get(k, 0) or 0) * v for k, v in P.items()}
    ps = sum(pr.values()) + 586 * float(r["units"])
    w = float(r["wall_us"]) / 1e6
    for k in P: tot[k] += float(r.get(k, 0) or 0)
    tw += w; tu += float(r["units"])
    if w > 5:
        top = sorted(pr.items(), key=lambda kv: -kv[1])[:4]
        print(r["turn"], r["root"], r["units"], "%.1f" % w, "%.1f" % (ps / 1e9), "%.1f" % (w / max(1e-9, ps / 1e9)),
              " ".join("%s=%.1f" % (k[2:], v / 1e9) for k, v in top))
ps = sum(tot[k] * P[k] for k in P) + 586 * tu
print("TOTAL wall_s=%.1f priced_s=%.1f units=%d" % (tw, ps / 1e9, tu), " ".join("%s=%d" % (k[2:], v) for k, v in tot.items()))
