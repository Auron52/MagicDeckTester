#!/usr/bin/env python3
"""Arm (a3) (MTG_CTRL_CLOCK_SWINGS=3) against arm (a) (swings 2, the default) on (a)'s ee50 full-only subset, v4 freeze.

A MEASUREMENT for the USER's open question "clock swings 2 vs 3": never an adoption.

usage: ee-v2-a3-compare.py <a3-results.json> <a-ee50-results.json> --a3-map <mapping-v4-a3> --a-map <mapping-v4>
                           --a3-passes <dir>... --v4-passes <dir>... [--out txt] [--json out.json]

Score: the HEADLINE reading (reserve2 Wave, FoV target per matchup; control_replay.arm_readings (a)), chain (lead) and
prefix forms, paired per control game (same seeds 8200001 + gi; se = se of the per-game difference, seeds fixed), per
gauntlet deck E_d paired the same way; decks with |delta| > 2 se are listed. Cells: every (deck, key, gi) cell (a3)
measured, against (a)'s record of the same cell (kill round, unkilled = 16). Cost: (a3)'s cpu summed over its passes,
beside arms (b) and (c) (the same ee50 x 20 full-only scope) from the v4 pooled passes (job prefixes XB__ / XC__)."""
import argparse
import json
import math
import os
import re
import sys
from collections import defaultdict

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import control_replay as cr  # noqa: E402
import control_score as cs  # noqa: E402

JOB_RE = re.compile(r"^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)")


def mse(xs):
    n = len(xs)
    m = sum(xs) / n
    v = sum((x - m) ** 2 for x in xs) / (n - 1) if n > 1 else 0.0
    return m, math.sqrt(v / n)


def per_game(res, form):
    h = cs.check_horizon(res.get("horizon", cs.DEFAULT_HORIZON))
    r, _ = cr.select_arms(res, cr.HEADLINE_WAVE, "matchup", h)
    return {g["game"]: (g, cs.score_game(g, h, form)) for g in r["games"]}


def load_records(mapping_dir, want_swings):
    """-> {(deck, key, gi): best record} over the records whose stamp has ctrl_clock_swings == want_swings (None = no
    field, the default 2) and ctrl_block rule / ctrl_attack hold."""
    out = {}
    for fn in sorted(os.listdir(mapping_dir)):
        if not fn.endswith(".jsonl"):
            continue
        d = fn[:-6]
        with open(os.path.join(mapping_dir, fn)) as f:
            for line in f:
                line = line.strip()
                if not line:
                    continue
                r = json.loads(line)
                st = r["stamp"]
                if st.get("ctrl_block") != "rule" or st.get("ctrl_attack") != "hold":
                    continue
                if st.get("ctrl_clock_swings") != want_swings:
                    continue
                k = (d, r["key"], r["gi"])
                old = out.get(k)
                if old is None or cr.better(r, old):
                    out[k] = r
    return out


def kround(r):
    return r["k_ctrl"] if r["k_ctrl"] is not None else 16


def pass_cpu(dirs, prefix=""):
    tot = 0
    n = 0
    for d in dirs:
        p = os.path.join(d, "batch.out")
        if not os.path.exists(p):
            continue
        with open(p, errors="replace") as f:
            for line in f:
                m = JOB_RE.match(line.strip())
                if m and m.group(1).startswith(prefix):
                    tot += int(m.group(7))
                    n += int(m.group(2))
    return tot / 3.6e6, n


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("a3")
    ap.add_argument("a")
    ap.add_argument("--a3-map", required=True)
    ap.add_argument("--a-map", required=True)
    ap.add_argument("--a3-passes", nargs="*", default=[])
    ap.add_argument("--v4-passes", nargs="*", default=[])
    ap.add_argument("--out", default="")
    ap.add_argument("--json", default="")
    a = ap.parse_args()
    new, old = json.load(open(a.a3)), json.load(open(a.a))
    out = {"a3": a.a3, "a": a.a, "forms": {}}
    lines = ["arm (a3) MTG_CTRL_CLOCK_SWINGS=3 vs arm (a) swings 2 (default), v4 freeze, ee50 x 20 gauntlet seeds, full "
             "only, cap none; headline reading (reserve2, FoV per matchup), paired by control game (se = se of the "
             "per-game difference, seeds fixed). A MEASUREMENT for the USER's decision, not an adoption."]
    for form in ("chain", "prefix"):
        pn, po = per_game(new, form), per_game(old, form)
        gis = sorted(set(pn) & set(po))
        en = [pn[g][1]["e"] for g in gis]
        eo = [po[g][1]["e"] for g in gis]
        mn, sn = mse(en)
        mo, so = mse(eo)
        md, sd = mse([x - y for x, y in zip(en, eo)])
        decks = sorted(set(pn[gis[0]][1]["per_deck"]) & set(po[gis[0]][1]["per_deck"]))
        rows = []
        for dk in decks:
            xs = [pn[g][1]["per_deck"][dk] for g in gis]
            ys = [po[g][1]["per_deck"][dk] for g in gis]
            m1, _ = mse(xs)
            m0, _ = mse(ys)
            mdd, sdd = mse([x - y for x, y in zip(xs, ys)])
            rows.append({"deck": dk, "a3": m1, "a": m0, "delta": mdd, "se": sdd})
        moving = [r for r in rows if r["se"] > 0 and abs(r["delta"]) > 2 * r["se"]]
        moved_any = [r for r in rows if r["delta"] != 0]
        f = {"games": len(gis), "E_a3": mn, "se_a3": sn, "E_a": mo, "se_a": so, "delta": md, "se_delta": sd,
             "per_deck": rows, "decks_over_2se": [r["deck"] for r in moving],
             "decks_any_change": [r["deck"] for r in moved_any]}
        out["forms"][form] = f
        lines += ["", "form %s: %d control games" % (form, len(gis)),
                  "  E  a3 %.3f +- %.3f   a %.3f +- %.3f   delta (a3 - a) %+.4f +- %.4f (paired)"
                  % (mn, sn, mo, so, md, sd),
                  "  decks with any change: %d of %d; |delta| > 2 se: %s" % (
                      len(moved_any), len(rows), ", ".join("%s %+.3f (z %+.1f)" % (r["deck"], r["delta"],
                                                                                 r["delta"] / r["se"])
                                                       for r in moving) or "none"),
                  "  per deck E_d with any change (sorted by paired delta; HIGHER E = the gauntlet kills later):",
                  "    %-18s %7s %7s %8s %7s %6s" % ("deck", "a3", "a", "delta", "se", "z")]
        for r in sorted(moved_any, key=lambda r: r["delta"]):
            z = r["delta"] / r["se"] if r["se"] > 0 else float("nan")
            lines.append("    %-18s %7.3f %7.3f %+8.4f %7.4f %+6.1f" % (r["deck"], r["a3"], r["a"], r["delta"],
                                                                       r["se"], z))
    # cells
    r3 = load_records(a.a3_map, 3)
    ra = load_records(a.a_map, None)
    cells = defaultdict(lambda: defaultdict(int))
    for k, r in r3.items():
        o = ra.get(k)
        c = cells[k[0]]
        if o is None:
            c["no_a"] += 1
            continue
        c["n"] += 1
        c["same_digest"] += r["digest"] == o["digest"]
        d = kround(r) - kround(o)
        c["earlier"] += d < 0
        c["later"] += d > 0
        c["dk"] += d
    tot = defaultdict(int)
    for c in cells.values():
        for k, v in c.items():
            tot[k] += v
    out["cells"] = {d: dict(c) for d, c in cells.items()}
    out["cells_total"] = dict(tot)
    lines += ["", "cells (a3 vs a, same deck/key/gi): %d paired (%d a3 cells without an (a) record), digest-identical "
              "%d (%.1f%%); the gauntlet kills EARLIER under swings 3 in %d, LATER in %d; sum of kill-round deltas %+d"
              % (tot["n"], tot["no_a"], tot["same_digest"], 100.0 * tot["same_digest"] / max(1, tot["n"]),
                 tot["earlier"], tot["later"], tot["dk"]),
              "  per deck (changed cells only): deck  paired  earlier  later  sum_dk"]
    for d, c in sorted(cells.items(), key=lambda kv: kv[1]["dk"]):
        if c["earlier"] or c["later"]:
            lines.append("    %-16s %6d %7d %6d %+7d" % (d, c["n"], c["earlier"], c["later"], c["dk"]))
    # cost
    c3, n3 = pass_cpu(a.a3_passes)
    cb, nb = pass_cpu(a.v4_passes, "XB__")
    cc, nc = pass_cpu(a.v4_passes, "XC__")
    out["cost"] = {"a3_core_h": c3, "a3_games": n3, "b_core_h": cb, "b_games": nb, "c_core_h": cc, "c_games": nc}
    lines += ["", "cost (cpu core-hours, all passes): a3 %.1f (%d games played)   b %.1f (%d)   c %.1f (%d)" % (
        c3, n3, cb, nb, cc, nc)]
    txt = "\n".join(lines)
    print(txt)
    if a.out:
        open(a.out, "w").write(txt + "\n")
    if a.json:
        json.dump(out, open(a.json, "w"), indent=1)


if __name__ == "__main__":
    main()
