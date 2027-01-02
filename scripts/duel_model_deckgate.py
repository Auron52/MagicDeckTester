#!/usr/bin/env python3
"""spd-model X1b: the per-deck unanimity gate (the simplest "model": one m per deck). usage: COSTDIR DEC.jsonl ...
For each deck and m in 4..7: how often worlds 0..m-1 agree (all won, same plan), their agreement with the K = 8 pick
(exact / material-or-win-equal) and the estimated CPU saved. Then the gate that picks, per deck, the smallest m whose
material-or-win-equal agreement is >= 99% on the FIRST half of the deals and reports it on the SECOND half (held out)."""
import collections, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import duel_model_lib as L  # noqa: E402
import duel_model_agree as A  # noqa: E402


def main():
    costs = A.load_costs(sys.argv[1])
    rows = [r for r in L.load(sys.argv[2:]) if r["deck"] in A.DECKS and r["opp"] in A.DECKS]
    mapped = [(r,) + L.world_cands(r) for r in rows]
    dc = A.decision_costs(rows, costs)
    tot = sum(d["cpu"] for d in dc if d)
    deals = sorted({r["deal"] for r in rows})
    half = {d: (i % 2) for i, d in enumerate(deals)}
    stat = collections.defaultdict(lambda: collections.Counter())
    for i, (r, wc, played, _) in enumerate(mapped):
        for m in (4, 5, 6, 7):
            maj, nmaj, _, _ = A.first_m(wc, m)
            if maj is None or nmaj != m:
                continue
            ex = maj == played
            mat = ex
            if not ex:
                km, kp = L.cand_key(r, maj), L.cand_key(r, played)
                wp, wm = L.cand_wins(r, played, False), L.cand_wins(r, maj, True)
                mat = (km and kp and L.material(km) == L.material(kp)) or (wp is not None and wm is not None and wm >= wp)
            c = dc[i]
            sv = ((8 - m) / 8.0 * (c["worlds"] + c["fc_main"] + c["cf"]) + c["stage2"]) if c else 0.0
            for h in (half[r["deal"]], 2):
                k = (r["deck"], m, h)
                stat[k]["n"] += 1; stat[k]["ex"] += ex; stat[k]["mat"] += bool(mat); stat[k]["save"] += sv
    n_deck = collections.Counter(r["deck"] for r in rows)
    print(f"decision CPU {tot / 3600:.1f} h over {len(rows)} decisions")
    print("deck     m  fires  exact   mat|weq  CPU saved (of ALL decision CPU)")
    for d in A.DECKS:
        for m in (4, 5, 6, 7):
            s = stat[(d, m, 2)]
            if s["n"]:
                print(f"{d:8s} {m}  {s['n'] / n_deck[d]:5.1%}  {s['ex'] / s['n']:6.2%}  {s['mat'] / s['n']:6.2%}  "
                      f"{s['save'] / tot:6.2%}")
    for tgt in (0.99, 0.995):
        pick, held = {}, collections.Counter()
        for d in A.DECKS:
            for m in (4, 5, 6, 7):
                s = stat[(d, m, 0)]
                if s["n"] >= 20 and s["mat"] / s["n"] >= tgt:
                    pick[d] = m
                    break
            if d in pick:
                s = stat[(d, pick[d], 1)]
                for k in ("n", "ex", "mat", "save"):
                    held[k] += s[k]
        tot1 = sum(dc[i]["cpu"] for i, r in enumerate(rows) if dc[i] and half[r["deal"]] == 1)
        print(f"gate @{tgt}: m per deck (fit on half 0) {pick}; held-out half 1: fires {held['n']}, exact "
              f"{held['ex'] / max(1, held['n']):.2%}, mat|weq {held['mat'] / max(1, held['n']):.2%}, CPU saved "
              f"{held['save'] / max(1, tot1):.1%}")


if __name__ == "__main__":
    main()
