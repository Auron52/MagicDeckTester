#!/usr/bin/env python3
"""spd-model X1: can the first m worlds (of K = 8) predict the K = 8 pick?  (docs/design/duel-spd-model.md section 3.1)

usage: duel_model_agree.py COSTDIR DEC.jsonl [DEC.jsonl ...]
  COSTDIR holds cost_<set>.csv from scripts/duel_move_cost.py --csv (half-turn CPU split: worlds / stage2 / fc_main / cf).

For every K = 8 root decision (non-adaptive, deduped):
  * rule U(m): worlds 0..m-1 all found a win with the SAME candidate -> predict that candidate;
  * model M(m): logistic P(K = 8 pick == majority candidate of worlds 0..m-1) from the first m worlds' agreement and
    simple state features, grouped 5-fold CV by deal; thresholds at 98 / 99 / 99.5% held-out precision.
"Agreement" = the predicted candidate IS the K = 8 played candidate. "Win regret" = worlds won (K = 8 table) by the
played candidate minus by the predicted one (0 = tied on the win% key; the pick then differs only on the turn-sum or a
later key). Saved CPU is an ESTIMATE: stopping at m saves (8 - m)/8 of the decision's world searches, main forecasts and
counterfactual games plus its whole stage 2 (the agreed plan needs no vote) -- see the doc for the assumption.
"""
import collections
import csv
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import duel_model_lib as L  # noqa: E402

DECKS = ["EE", "Stompy", "Merfolk", "Cyclone", "MBurn"]


def load_costs(costdir):
    """(set, job, side, round) -> half-turn components."""
    out = {}
    for fn in os.listdir(costdir):
        if not (fn.startswith("cost_") and fn.endswith(".csv")):
            continue
        st = fn[5:-4]
        for r in csv.DictReader(open(os.path.join(costdir, fn))):
            if r["type"] != "turn":
                continue
            key = (st, r["job"], r["side"], int(r["round"]))
            c = {k: float(r[k]) for k in ("cpu", "worlds", "stage2", "fc_main", "cf")}
            if key in out:   # a replayed job: keep the larger (the finished one)
                if c["cpu"] <= out[key]["cpu"]:
                    continue
            out[key] = c
    return out


def decision_costs(rows, costs):
    """Attribute each half-turn's components to its decisions: worlds/fc/cf split equally, stage2 by scored cells."""
    by_ht = collections.defaultdict(list)
    for i, r in enumerate(rows):
        by_ht[(r["set"], r["job"], r["side"], r["round"])].append(i)
    dc = [None] * len(rows)
    for key, ix in by_ht.items():
        c = costs.get(key)
        if not c:
            continue
        n = len(ix)
        ns = sum(rows[i]["n_score"] for i in ix)
        for i in ix:
            s2 = c["stage2"] * (rows[i]["n_score"] / ns if ns else 1.0 / n)
            dc[i] = {"worlds": c["worlds"] / n, "stage2": s2, "fc_main": c["fc_main"] / n, "cf": c["cf"] / n}
            dc[i]["cpu"] = sum(dc[i].values())
    return dc


def first_m(wc, m):
    sub = wc[:m]
    cnt = collections.Counter(x for x in sub if x is not None)
    if not cnt:
        return None, 0, len(sub), 0
    maj, nmaj = sorted(cnt.items(), key=lambda t: (-t[1], t[0]))[0]
    return maj, nmaj, sum(1 for x in sub if x is None), len(cnt)


def feats(r, wc, m):
    maj, nmaj, nnone, ndist = first_m(wc, m)
    ws = r["worlds"][:m]
    wts = [w["wt"] for w, c in zip(ws, wc[:m]) if c == maj and c is not None]
    f = r["feats"]
    x = [nmaj / m, nnone / m, ndist, 1.0 if nmaj == m else 0.0,
         (max(wts) - min(wts)) if wts else 10.0, (sum(wts) / len(wts) - r["turn"]) if wts else 15.0,
         min(w["wt"] for w in ws) - r["turn"],
         (ws[0]["opts"] or 0) ** 0.5, r["round"], 1.0 if r["phase"] == "MAIN_1" else 0.0,
         f["own_life"], f["opp_life"], f["own_hand"], f["opp_hand"], f["own_castable"], f["own_creatures"],
         f["opp_creatures"], f["opp_power"], f["own_power"], f["own_instants"]]
    x += [1.0 if r["deck"] == d else 0.0 for d in DECKS] + [1.0 if r["opp"] == d else 0.0 for d in DECKS]
    return x


def main():
    costdir = sys.argv[1]
    rows = L.load(sys.argv[2:])
    costs = load_costs(costdir)
    rows = [r for r in rows if r["deck"] in DECKS and r["opp"] in DECKS]
    mapped = [(r,) + L.world_cands(r) for r in rows]
    bad = sum(1 for t in mapped if not t[3])
    mapped = [t for t in mapped if t[3]]
    rows = [t[0] for t in mapped]
    dc = decision_costs(rows, costs)
    print(f"decisions K=8 (5-deck, deduped): {len(rows) + bad}; world->candidate mapping failed on {bad}; used {len(rows)}")
    voted = sum(1 for r in rows if r["vote"] is not None)
    print(f"voted {voted} ({voted / len(rows):.0%}); unanimous (no vote) {len(rows) - voted}")
    with_cost = [i for i in range(len(rows)) if dc[i]]
    tot = {k: sum(dc[i][k] for i in with_cost) for k in ("cpu", "worlds", "stage2", "fc_main", "cf")}
    print(f"decisions with a half-turn cost join: {len(with_cost)}; their CPU {tot['cpu'] / 3600:.1f} h "
          f"(worlds {tot['worlds'] / tot['cpu']:.0%}, stage2 {tot['stage2'] / tot['cpu']:.0%}, "
          f"fc_main {tot['fc_main'] / tot['cpu']:.0%}, cf {tot['cf'] / tot['cpu']:.0%})")

    def saving(i, m):
        c = dc[i]
        if not c:
            return 0.0
        return (8 - m) / 8.0 * (c["worlds"] + c["fc_main"] + c["cf"]) + c["stage2"]

    allnone = sum(1 for (r, wc, pl, _) in mapped if all(x is None for x in wc))
    print(f"decisions where NO world found a win (the K fallback / plateau; early stop not applicable): {allnone}")

    def grade(r, maj, played):
        """(exact, material, win-equivalent) agreement of the early pick `maj` with the K = 8 pick."""
        if maj is None:
            return 0, 0, 0
        if maj == played:
            return 1, 1, 1
        km, kp = L.cand_key(r, maj), L.cand_key(r, played)
        mat = 1 if (km is not None and kp is not None and L.material(km) == L.material(kp)) else 0
        wp = L.cand_wins(r, played, optimistic=False)
        wm = L.cand_wins(r, maj, optimistic=True)
        weq = 1 if (wp is not None and wm is not None and wm >= wp) else 0
        return 0, mat, weq

    for m in (4, 5, 6):
        print(f"\n=== m = {m} (stop after worlds 0..{m - 1}) ===")
        sel, g_ex, g_mat, g_weq, g_any = 0, 0, 0, 0, 0
        save = {"ex": 0.0, "any": 0.0}
        per_deck = collections.defaultdict(lambda: [0, 0, 0, 0])
        y, yw, X, G, MAJ, GR = [], [], [], [], [], []
        for i, (r, wc, played, _) in enumerate(mapped):
            maj, nmaj, nnone, ndist = first_m(wc, m)
            ex, mat, weq = grade(r, maj, played)
            y.append(ex)
            yw.append(1 if (mat or weq) else 0)
            GR.append((ex, mat, weq))
            X.append(feats(r, wc, m))
            G.append(r["deal"])
            MAJ.append(maj)
            per_deck[r["deck"]][0] += 1
            if maj is not None and nmaj == m:
                sel += 1
                per_deck[r["deck"]][1] += 1
                g_ex += ex
                g_mat += mat
                g_weq += weq
                g_any += 1 if (mat or weq) else 0
                per_deck[r["deck"]][2] += ex
                per_deck[r["deck"]][3] += 1 if (mat or weq) else 0
                if ex:
                    save["ex"] += saving(i, m)
                save["any"] += saving(i, m)
        print(f"rule U({m}) (worlds 0..{m - 1} found a win with the same plan): fires on {sel}/{len(rows)} = "
              f"{sel / len(rows):.1%}; vs the K=8 pick: exact {g_ex / max(1, sel):.2%}, same non-land cards "
              f"{g_mat / max(1, sel):.2%}, no fewer worlds won {g_weq / max(1, sel):.2%}, material-or-win-equal "
              f"{g_any / max(1, sel):.2%}; est. CPU saved if it stopped on every firing {save['any'] / tot['cpu']:.1%} "
              f"of decision CPU")
        print("  per deck (fires / exact / mat-or-weq): " + ", ".join(
            f"{d} {v[1] / v[0]:.0%}/{v[2] / max(1, v[1]):.1%}/{v[3] / max(1, v[1]):.1%}" for d, v in sorted(per_deck.items())))
        for tname, yy in (("exact", y), ("material-or-win-equal", yw)):
            p = L.cv_predict(X, yy, G, k=5, l2=3.0)
            print(f"model M({m}) target={tname}: base rate {sum(yy) / len(yy):.3f}  held-out AUC {L.auc(p, yy):.3f}  "
                  f"Brier {L.brier(p, yy):.3f}")
            for lo, hi, n, mp, my in L.calib_table(p, yy):
                print(f"    p in [{lo:.2f},{hi:.2f}): n={n} mean p={mp:.3f} actual={my:.3f}")
            for tgt in (0.97, 0.98, 0.99):
                thr = L.threshold_for_precision(p, yy, tgt)
                if thr is None:
                    print(f"  precision {tgt}: unreachable")
                    continue
                s = [i for i in range(len(yy)) if p[i] >= thr and MAJ[i] is not None]
                a = sum(yy[i] for i in s)
                sv = sum(saving(i, m) for i in s)
                print(f"  precision {tgt}: thr {thr:.3f} fires {len(s)}/{len(yy)} = {len(s) / len(yy):.1%}, agree "
                      f"{a / max(1, len(s)):.2%}, est. CPU saved {sv / tot['cpu']:.1%}")


if __name__ == "__main__":
    main()
