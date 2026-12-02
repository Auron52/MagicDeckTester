#!/usr/bin/env python3
"""How much would a same-round merge have moved v1's E? (v2 prep, 2026-12-02; logs/control-mode/v2-prep.md)

v1 had no bodies, but it did have rounds with several effects (loop + land lock, an O-Ring beside Force of Vigor, ...).
Merging every same-round run of v1's effects keeps only the LAST level of each round (its key is the unmerged key of
that level, so the measured cell is the same): dropping the intermediate prefix terms is exactly what the body merge
does to the v2 schedule. This re-scores v1's assembled results that way, headline reading, both forms, full and every
"without kind X" row, and counts the non-monotone same-round cells (an intermediate level delaying more than the
round's last level, or less than the level before the round) that make the difference.

    python3 logs/control-mode/v2-merge-proxy.py logs/control-mode/ee-stage2-results.json
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "scripts"))
import control_replay as cr  # noqa: E402
import control_score as cs  # noqa: E402


def last_of_round(rounds):
    """Indices of the last effect of each round (rounds sorted)."""
    return [i for i in range(len(rounds)) if i == len(rounds) - 1 or rounds[i + 1] != rounds[i]]


def merged_game(g):
    """The game with every same-round run cut to its last level (full and each without row)."""
    out = dict(g)
    effs = g["effects"]
    rounds = [e["round"] for e in effs]
    keep = last_of_round(rounds)
    out["effects"] = [dict(effs[i], kinds=sorted({effs[j]["kind"] for j in range(len(effs))
                                                  if effs[j]["round"] == effs[i]["round"]})) for i in keep]
    out["gauntlet"] = {d: [dict(r, prefix_k=[r["prefix_k"][i] for i in keep]) for r in recs]
                       for d, recs in g["gauntlet"].items()}
    wo = {}
    for kind, bd in (g.get("without") or {}).items():
        sub = [e for e in effs if e["kind"] != kind]
        kk = last_of_round([e["round"] for e in sub])
        wo[kind] = {d: [dict(r, prefix_k=[r["prefix_k"][i] for i in kk]) for r in recs] for d, recs in bd.items()}
    out["without"] = wo
    return out


def nonmono(res, h):
    """Count same-round runs and the pairs whose cells are non-monotone inside a run."""
    runs = pairs = up = down = 0
    for g in res["games"]:
        rounds = [e["round"] for e in g["effects"]]
        idx = []
        i = 0
        while i < len(rounds):
            j = i
            while j + 1 < len(rounds) and rounds[j + 1] == rounds[i]:
                j += 1
            if j > i:
                idx.append((i, j))
            i = j + 1
        runs += len(idx)
        for recs in g["gauntlet"].values():
            for r in recs:
                ds = [cs.delay(r.get("k"), x) for x in r["prefix_k"]]
                for i, j in idx:
                    pairs += 1
                    before = ds[i - 1] if i else 0.0
                    if any(ds[m] > ds[j] for m in range(i, j)):
                        up += 1
                    if any(ds[m] < before for m in range(i, j)):
                        down += 1
    return runs, pairs, up, down


def main():
    res = json.load(open(sys.argv[1]))
    h = res.get("horizon", cs.DEFAULT_HORIZON)
    head = cr.default_arm(res, h)
    mres = dict(head, games=[merged_game(g) for g in head["games"]])
    runs, pairs, up, down = nonmono(head, h)
    print("v1 (%s): %d same-round runs of >= 2 effects in %d games; %d (run, gauntlet pair)s; non-monotone: %d with "
          "an intermediate level delaying MORE than the run's last level, %d with one delaying LESS than the level "
          "before the run" % (sys.argv[1], runs, len(head["games"]), pairs, up, down))
    for form in ("chain", "prefix"):
        a = cs.score_report(head, h, form)
        b = cs.score_report(mres, h, form)
        print("  %-6s full E %.4f -> merged %.4f (%+.4f)" % (form, a["E"], b["E"], b["E"] - a["E"]))
        for k in sorted(a["e_without"]):
            print("         -%-17s %.4f -> %.4f (%+.4f)" % (k, a["e_without"][k], b["e_without"][k],
                                                          b["e_without"][k] - a["e_without"][k]))


if __name__ == "__main__":
    main()
