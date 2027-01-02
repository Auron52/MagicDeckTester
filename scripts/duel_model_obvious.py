#!/usr/bin/env python3
"""spd-model X3: is a decision "obvious" BEFORE any world is searched?  (docs/design/duel-spd-model.md 3.3)

usage: duel_model_obvious.py DEC.jsonl [DEC.jsonl ...]

Target: all 8 worlds' own searches found a win with the same plan (no vote ran) -- the decisions that already skip stage
2. Features: only what a provider can read at the decision point on the side's own view (public board, own hand, round,
phase, matchup, and the root menu size = world 0's committed-pass option count, a move-generator fact). Held-out
logistic, grouped 5-fold CV by deal. Reported: AUC, calibration, and the share of decisions the classifier marks obvious
at 95 / 98 / 99% precision -- the population where a provider-side prune (or a K = 4 start) would be least risky.
"""
import collections
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import duel_model_lib as L  # noqa: E402

DECKS = ["EE", "Stompy", "Merfolk", "Cyclone", "MBurn"]


def main():
    rows = [r for r in L.load(sys.argv[1:]) if r["deck"] in DECKS and r["opp"] in DECKS]
    X, y, G, D = [], [], [], []
    for r in rows:
        wc, played, ok = L.world_cands(r)
        if all(x is None for x in wc):
            continue   # plateau (no world wins): a different decision kind
        f = r["feats"]
        opts = r["worlds"][0]["opts"] or 0
        X.append([opts ** 0.5, 1.0 if opts <= 1 else 0.0, r["round"], 1.0 if r["phase"] == "MAIN_1" else 0.0,
                  1.0 if r["phase"] in ("END", "COMBAT") else 0.0,
                  f["own_life"], f["opp_life"], f["own_hand"], f["opp_hand"], f["own_hand_lands"], f["own_castable"],
                  f["own_castable_now"], f["own_distinct_spells"], f["own_distinct_lands"], f["own_instants"],
                  f["own_lands"], f["opp_lands"], f["own_creatures"], f["opp_creatures"], f["own_power"],
                  f["opp_power"], f["opp_evasive"], 1.0 if r["on_play"] else 0.0]
                 + [1.0 if r["deck"] == d else 0.0 for d in DECKS] + [1.0 if r["opp"] == d else 0.0 for d in DECKS])
        y.append(1 if r["vote"] is None else 0)
        G.append(r["deal"])
        D.append(r["deck"])
    print(f"decisions (some world wins): {len(y)}; unanimous (no vote): {sum(y)} = {sum(y) / len(y):.1%}")
    triv = sum(1 for x, t in zip(X, y) if x[1] == 1.0)
    print(f"  root menu of <= 1 option: {triv} ({triv / len(y):.1%}); of those unanimous "
          f"{sum(t for x, t in zip(X, y) if x[1] == 1.0) / max(1, triv):.1%}")
    p = L.cv_predict(X, y, G, k=5, l2=3.0)
    print(f"held-out AUC {L.auc(p, y):.3f}  Brier {L.brier(p, y):.3f} (constant {L.brier([sum(y) / len(y)] * len(y), y):.3f})")
    for lo, hi, n, mp, my in L.calib_table(p, y):
        print(f"    p in [{lo:.2f},{hi:.2f}): n={n} mean p={mp:.3f} actual={my:.3f}")
    for tgt in (0.95, 0.98, 0.99):
        thr = L.threshold_for_precision(p, y, tgt)
        if thr is None:
            print(f"  precision {tgt}: unreachable")
            continue
        s = [i for i in range(len(y)) if p[i] >= thr]
        nontriv = [i for i in s if X[i][1] != 1.0]
        print(f"  precision {tgt}: thr {thr:.3f} marks {len(s) / len(y):.1%} obvious ({len(nontriv) / len(y):.1%} with a "
              f"menu > 1), actual {sum(y[i] for i in s) / max(1, len(s)):.2%}")
    per = collections.defaultdict(list)
    for d, pp, t in zip(D, p, y):
        per[d].append((pp, t))
    print("per deck AUC: " + ", ".join(f"{d} {L.auc([a for a, _ in v], [b for _, b in v]):.3f} (n={len(v)}, "
                                        f"unan {sum(b for _, b in v) / len(v):.0%})" for d, v in sorted(per.items())))


if __name__ == "__main__":
    main()
