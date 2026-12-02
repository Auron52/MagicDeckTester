#!/usr/bin/env python3
"""v2 body-screen validation (logs/control-mode/v2-screen.md): exact vs screened / approximate cells on the 12
fold-affected EE games x 10 gauntlet seeds, arm (a) (blocking rule + hold-back), frozen v2 binary, every cell
measured (body copy OFF) into a scratch mapping dir.

  python3 logs/control-mode/v2-screen/validate.py <scratch mapping dir> [--out report.txt]

1. COPY, per cell: each body key's measured cell against its body-free key's cell (the baseline game when nothing
   else is left): kill round and digest.
2. COPY, per pair and headline: assemble with --body-copy off / exact / evasion on the copy-class decks (full +
   without), E per pair (chain and prefix), the subset E and every "without" row.
3. FOLD: assemble every deck, full schedule, fold off vs on: per-pair E, per-deck E_d, the 12-game E; the 200-game
   headline shift = (mean shift over the fold-affected games) x (96 / 200 affected).
4. Bodies alone: every first-level body-only cell against the undisrupted baseline game (kill round), per deck.
"""
import json
import os
import sys
from collections import Counter, defaultdict

W = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, os.path.join(W, "scripts"))
import control_replay as cr  # noqa: E402
import control_score as cs  # noqa: E402
import control_gauntlet as cg  # noqa: E402

SCHED = os.path.join(W, "logs/control-mode/schedule/v2/Enchanted_Evening.bodies.json")
SUBSET = os.path.join(W, "logs/control-mode/subsets/ee12fold.json")
BASE = os.path.join(W, "logs/control-mode/baseline40-v2")
COPY_DECKS = ("th", "mazesend", "dragonstorm")
CLASS = {"th": "no_attacker", "mazesend": "no_attacker", "dragonstorm": "evasive", "gods": "observed",
         "galadriel": "observed", "cyclone": "observed", "mill": "observed"}
HELD = os.path.join(W, "logs/control-mode/subsets/ee12held.json")
NSEEDS = 10
# Gauntlet games left out: the frozen v2 binary SEGFAULTS (ApplyFirebreathing, blocking on) in angels gi 6 under the
# key "exile_until:2..;body:3-15:3/3:name=Oblivion Ring;exile:4-15:creature:loop..;body:4-15:4/4:name=Parallax Wave"
# (validation.txt, "engine crash"); every other cell of that game is measured, but one missing cell would drop it.
EXCLUDE = {("angels", 6)}
H = cs.DEFAULT_HORIZON


def setup(mapping):
    cr.BLOCK.clear()
    cr.BLOCK.update({"ctrl_block": "rule", "ctrl_attack": "hold"})
    fz = cr.load_freeze(mapping)
    gis = cr.read_games_subset(SUBSET)
    sch = cr.apply_games_subset(cr.load_schedules([SCHED]), gis)
    tables = cr.load_gauntlet_tables(BASE, None, cg.gauntlet())
    for d, gi in EXCLUDE:
        if gi == "*":
            tables.pop(d, None)
            continue
        tables[d] = dict(tables[d], games=[g for g in tables[d]["games"] if g["gi"] != gi])
    return fz["data"]["cards"]["path"], sch, tables


def pair_es(res, form):
    """{(game, deck, gi): E} and {game: E(g)} for a results doc (headline arm already selected)."""
    out, per_game = {}, {}
    for g in res["games"]:
        w = cs.censor_w(g["w"], H)
        rounds = [e["round"] for e in g["effects"]]
        for d, recs in g["gauntlet"].items():
            for r in recs:
                ds = [cs.delay(r["k"], x) for x in r["prefix_k"]]
                out[(g["game"], d, r["gi"])] = cs.pair_score(w, rounds, ds, form)
        per_game[g["game"]] = cs.score_game(g, H, form)
    return out, per_game


def assemble(sch, tables, mapping, copy, fold, without, cards):
    cr.set_body_screens(copy, fold, tables, cards)
    s = cr.apply_body_fold(sch) if fold else sch
    return cr.assemble(s, tables, H, without, "none", mapping, False, NSEEDS)


def main(argv):
    mapping = os.path.abspath(argv[0])
    for x in (argv[argv.index("--exclude") + 1].split(",") if "--exclude" in argv else []):
        d, gi = x.split(":")
        EXCLUDE.add((d, gi if gi == "*" else int(gi)))
    out = argv[argv.index("--out") + 1] if "--out" in argv else None
    lines = []

    def p(x=""):
        print(x)
        lines.append(x)

    cards, sch, tables = setup(mapping)
    p("excluded gauntlet games: %s" % sorted(EXCLUDE, key=str))
    games = {g["gi"]: g for g in sch[0]["games"]}

    # ---- 1. copy, per cell
    p("== 1. COPY per cell: body key vs body-free key (frozen v2 binary, arm (a), 10 seeds; every stored cell, and "
      "HELD-OUT = keys of the ee12held games that no ee12fold game has)")
    held_keys = set()
    if os.path.exists(HELD):
        hs = cr.apply_games_subset(cr.load_schedules([SCHED]), cr.read_games_subset(HELD))
        fold_keys = set(cr.key_infos(sch, True))
        held_keys = set(cr.key_infos(hs, True)) - fold_keys
    for d in CLASS:
        if d not in tables:
            continue
        t = tables[d]
        sid = cr.stamp_id(cr.cell_stamp(t))
        cache = cr.load_cache(d, mapping)
        base = {g["gi"]: g for g in t["games"]}
        c = Counter()
        diffs = []
        for (s_, key, gi), rec in sorted(cache.items()):
            if s_ != sid or not cr.has_body(key):
                continue
            bf = cr.body_free_key(key)
            if bf is None:
                ref_k, ref_dg, src = base[gi]["k"], base[gi]["digest"], "baseline"
            else:
                r2 = cache.get((sid, bf, gi))
                if r2 is None:
                    c["no_ref"] += 1
                    continue
                ref_k, ref_dg, src = r2["k_ctrl"], r2["digest"], "cell"
            c["pairs_" + src] += 1
            same_k = rec["k_ctrl"] == ref_k
            if key in held_keys:
                c["held"] += 1
                c["held_k_same"] += same_k
            c["k_same"] += same_k
            c["digest_same"] += rec["digest"] == ref_dg
            if not same_k:
                diffs.append((key[:90], gi, ref_k, rec["k_ctrl"]))
        p("  %-12s class %-11s body cells %d (vs a cell %d, vs the baseline %d, no reference %d): kill round "
          "identical %d, digest identical %d; held-out %d, kill identical %d" % (
              d, CLASS[d], c["pairs_cell"] + c["pairs_baseline"], c["pairs_cell"], c["pairs_baseline"], c["no_ref"],
              c["k_same"], c["digest_same"], c["held"], c["held_k_same"]))
        for x in diffs[:10]:
            p("      DIFF %s gi %d: body-free %s, with bodies %s" % x)

    # ---- 2. copy, per pair and headline (copy decks only, full + without)
    p("\n== 2. COPY per pair: assembled E on the copy-class decks only (FULL schedule: a 'without' row's body-free "
      "key can be a key no row has, e.g. -removal then -blocker, which this batch did not measure), off vs exact vs "
      "evasion")
    sub = {d: tables[d] for d in COPY_DECKS}
    res = {m: assemble(sch, sub, mapping, m, False, False, cards) for m in ("off", "exact", "evasion")}
    for form in ("chain", "prefix"):
        base_pe, base_g = pair_es(res["off"], form)
        for m in ("exact", "evasion"):
            pe, pg = pair_es(res[m], form)
            nd = sum(1 for k in base_pe if abs(pe[k] - base_pe[k]) > 1e-12)
            mx = max(abs(pe[k] - base_pe[k]) for k in base_pe)
            e0 = cs.mean(v["e"] for v in base_g.values())
            e1 = cs.mean(v["e"] for v in pg.values())
            wo = {k: (cs.mean(v["e_without"].get(k, v["e"]) for v in pg.values())
                      - cs.mean(v["e_without"].get(k, v["e"]) for v in base_g.values()))
                  for k in sorted({k for v in base_g.values() for k in v["e_without"]})}
            p("  %-6s %-7s pairs %d, differing %d (max |dE| %.4f); E over these decks %.4f -> %.4f (%+.4f); "
              "without rows dE %s" % (form, m, len(base_pe), nd, mx, e0, e1, e1 - e0,
                                      ", ".join("%s %+.4f" % kv for kv in wo.items())))
        census = res["exact"]["census"]["cells"]
        p("    (exact: lookups %s)" % dict(census))

    # ---- 3. fold, every deck, full schedule
    p("\n== 3. FOLD (approximation): every deck, full schedule, fold off vs on (copy off)")
    r0 = assemble(sch, tables, mapping, "off", False, False, cards)
    r1 = assemble(sch, tables, mapping, "off", True, False, cards)
    for form in ("chain", "prefix"):
        pe0, g0 = pair_es(r0, form)
        pe1, g1 = pair_es(r1, form)
        dd = [pe1[k] - pe0[k] for k in pe0]
        up = sum(1 for x in dd if x > 1e-12)
        dn = sum(1 for x in dd if x < -1e-12)
        e0 = cs.mean(v["e"] for v in g0.values())
        e1 = cs.mean(v["e"] for v in g1.values())
        p("  %-6s pairs %d: E up %d, down %d, max up %.3f, max down %.3f; 12-game E %.4f -> %.4f (%+.4f); "
          "200-game headline shift ~ %+.4f (x 96/200 affected)"
          % (form, len(dd), up, dn, max(dd), min(dd), e0, e1, e1 - e0, (e1 - e0) * 96 / 200))
        pg = {gi: g1[gi]["e"] - g0[gi]["e"] for gi in g0}
        p("    per game dE(g): " + ", ".join("%d:%+.3f" % (gi, v) for gi, v in sorted(pg.items())))
        byd = defaultdict(list)
        for (gi, d, _s), v0 in pe0.items():
            byd[d].append(pe1[(gi, d, _s)] - v0)
        top = sorted(byd.items(), key=lambda kv: -abs(sum(kv[1]) / len(kv[1])))[:8]
        p("    largest per-deck mean dE_d: " + ", ".join("%s %+.3f" % (d, sum(v) / len(v)) for d, v in top))

    # ---- 4. bodies alone
    p("\n== 4. Bodies alone: first-level body-only cells against the undisrupted baseline game (kill round)")
    tot = Counter()
    rows = []
    for d, t in sorted(tables.items()):
        sid = cr.stamp_id(cr.cell_stamp(t))
        cache = cr.load_cache(d, mapping)
        base = {g["gi"]: g for g in t["games"]}
        c = Counter()
        for (s_, key, gi), rec in cache.items():
            if s_ != sid or gi not in base or not all(x.startswith("body:") for x in cr.key_spec(key).split(";")):
                continue
            k0 = base[gi]["k"]
            k1 = rec["k_ctrl"]
            c["n"] += 1
            if k1 == k0:
                c["same"] += 1
            elif k1 is None or (k0 is not None and k1 > k0):
                c["later"] += 1
            else:
                c["earlier"] += 1
            c["digest_same"] += rec["digest"] == base[gi]["digest"]
        tot.update(c)
        if c["n"]:
            rows.append((d, c))
    p("  all decks: %d body-only first-level cells: kill same %d, later %d, earlier %d; digest identical %d"
      % (tot["n"], tot["same"], tot["later"], tot["earlier"], tot["digest_same"]))
    for d, c in sorted(rows, key=lambda r: -(r[1]["later"] + r[1]["earlier"]) / r[1]["n"]):
        p("    %-16s n %3d same %3d later %3d earlier %3d digest-same %3d" % (d, c["n"], c["same"], c["later"],
                                                                            c["earlier"], c["digest_same"]))
    if out:
        with open(out, "w") as f:
            f.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
