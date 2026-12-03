#!/usr/bin/env python3
"""Two control-replay results paired per control game (generalised from ee-v2-d-compare.py for the v4 arms (a) (b)
(c) against each other and against arm (d)). Only the control games present in BOTH are paired (e.g. ee50).

usage: ee-v2-abc-compare.py <new-results.json> <old-results.json> --labels NEW OLD [--out txt] [--json out.json]

Both are scored on the HEADLINE reading (reserve2 Wave, FoV target per matchup; control_replay.arm_readings (a)) in
the lead (chain) form and in the prefix form. The control games pair by game index (same seeds 8200001 + gi); the
gauntlet pairs by (deck, gi). Paired se = the se of the per-control-game difference (seeds fixed, the report's
convention)."""
import argparse
import json
import math
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import control_replay as cr  # noqa: E402
import control_score as cs  # noqa: E402


def mse(xs):
    n = len(xs)
    m = sum(xs) / n
    v = sum((x - m) ** 2 for x in xs) / (n - 1) if n > 1 else 0.0
    return m, math.sqrt(v / n)


def per_game(res, form):
    h = cs.check_horizon(res.get("horizon", cs.DEFAULT_HORIZON))
    r, _ = cr.select_arms(res, cr.HEADLINE_WAVE, "matchup", h)
    return {g["game"]: (g, cs.score_game(g, h, form)) for g in r["games"]}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("new")
    ap.add_argument("old")
    ap.add_argument("--out", default="")
    ap.add_argument("--json", default="")
    ap.add_argument("--labels", nargs=2, default=["new", "old"])
    a = ap.parse_args()
    new, old = json.load(open(a.new)), json.load(open(a.old))
    out = {"new": a.new, "old": a.old, "labels": a.labels, "forms": {}}
    LN, LO = a.labels
    lines = ["%s vs %s, headline reading (reserve2, FoV per matchup), paired by control game (se = se of the "
             "per-game difference, seeds fixed)" % (LN, LO)]
    for form in ("chain", "prefix"):
        pn, po = per_game(new, form), per_game(old, form)
        gis = sorted(set(pn) & set(po))
        en = [pn[g][1]["e"] for g in gis]
        eo = [po[g][1]["e"] for g in gis]
        d = [x - y for x, y in zip(en, eo)]
        wn = [pn[g][1]["w"] for g in gis]
        wo = [po[g][1]["w"] for g in gis]
        mn, sn = mse(en)
        mo, so = mse(eo)
        md, sd = mse(d)
        # E - W per game (the control credit), paired
        cn = [x - w for x, w in zip(en, wn)]
        co = [x - w for x, w in zip(eo, wo)]
        mcd, scd = mse([x - y for x, y in zip(cn, co)])
        same_w = [g for g in gis if pn[g][1]["w"] == po[g][1]["w"]]
        dsw = [pn[g][1]["e"] - po[g][1]["e"] for g in same_w]
        msw, ssw = mse(dsw) if len(dsw) > 1 else (float("nan"), float("nan"))
        decks = sorted(set(pn[gis[0]][1]["per_deck"]) & set(po[gis[0]][1]["per_deck"]))
        rows = []
        for dk in decks:
            xs = [pn[g][1]["per_deck"][dk] for g in gis]
            ys = [po[g][1]["per_deck"][dk] for g in gis]
            m1, _ = mse(xs)
            m0, _ = mse(ys)
            mdd, sdd = mse([x - y for x, y in zip(xs, ys)])
            rows.append({"deck": dk, "new": m1, "old": m0, "delta": mdd, "se": sdd})
        f = {"games": len(gis), "E_new": mn, "se_new": sn, "E_old": mo, "se_old": so, "delta": md, "se_delta": sd,
             "W_new": sum(wn) / len(wn), "W_old": sum(wo) / len(wo),
             "credit_new": sum(cn) / len(cn), "credit_old": sum(co) / len(co), "credit_delta": mcd,
             "se_credit_delta": scd, "same_w_games": len(same_w), "delta_same_w": msw, "se_delta_same_w": ssw,
             "per_deck": rows}
        out["forms"][form] = f
        lines += ["", "form %s: %d games" % (form, len(gis)),
                  "  E  %s %.3f +- %.3f   %s %.3f +- %.3f   delta %+.3f +- %.3f (paired)" % (LN, mn, sn, LO, mo, so, md, sd),
                  "  W  %s %.3f   %s %.3f;  E - W  %s %+.3f  %s %+.3f  delta %+.3f +- %.3f (paired)"
                  % (LN, f["W_new"], LO, f["W_old"], LN, f["credit_new"], LO, f["credit_old"], mcd, scd),
                  "  games with the same W (%d): delta E %+.3f +- %.3f" % (len(same_w), msw, ssw),
                  "  per deck E_d (sorted by paired delta):",
                  "    %-18s %7s %7s %8s %7s %6s" % ("deck", LN[:7], LO[:7], "delta", "se", "z")]
        for r in sorted(rows, key=lambda r: r["delta"]):
            z = r["delta"] / r["se"] if r["se"] > 0 else float("nan")
            lines.append("    %-18s %7.3f %7.3f %+8.3f %7.3f %+6.1f" % (r["deck"], r["new"], r["old"], r["delta"],
                                                                     r["se"], z))
    txt = "\n".join(lines)
    print(txt)
    if a.out:
        open(a.out, "w").write(txt + "\n")
    if a.json:
        json.dump(out, open(a.json, "w"), indent=1)


if __name__ == "__main__":
    main()
