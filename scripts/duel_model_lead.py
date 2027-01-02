#!/usr/bin/env python3
"""spd-model X2: stage-2 ORDER -- the bound's leader and each candidate's world order (docs/design/duel-spd-model.md 3.2).

usage: duel_model_lead.py DEC.jsonl [DEC.jsonl ...]

Replays the sound bound (nck::CannotBeat: a candidate is dropped once its best case -- every unscored world a win this
turn -- is strictly worse than the leader's wins, then summed turn) on each recorded vote table and counts the stage-2
restricted searches ("cells") under:
  L0   today's leader: the most-proposed candidate (nck::BoundLeader; eligibility not in the trace: all eligible);
  ORC  the oracle leader: the candidate the K = 8 vote played (the tightest bound there is);
  MOD  a learned leader: argmax of a per-candidate logistic P(played) from stage-1 facts only (grouped CV by deal);
  and, per candidate, the world order: table order (today) vs "worst stage-1 world first" (model-free: the world whose
  own best line was slowest first) vs the oracle order (the candidate's own worst worlds first).
Any leader or order is a LOSSLESS re-price: the bound only drops candidates that cannot beat the leader, so the pick is
unchanged (checked below: the played candidate is never dropped). The idle pass is never bounded (USER hard rule).
A cell the recorded run never scored (possible only when a replayed order needs it) is counted as cost and read as a
win this turn (it can never help a later drop), so the savings are conservative.
Only the first stage-2 pass over the candidates in the final table is modelled (completeness rounds and re-scores are
not), the same for every arm.
"""
import collections
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import duel_model_lib as L  # noqa: E402

NW = L.NW
MAXT = 15


def agg(vals):
    wins = sum(1 for v in vals if v <= MAXT)
    s = sum(min(v, MAXT + 1) for v in vals)
    return wins, s


def better_wt(a, b):
    return a[0] > b[0] or (a[0] == b[0] and a[1] < b[1])


def cannot_beat(lead, vals, known, now):
    best = [vals[k] if known[k] else now for k in range(len(vals))]
    return better_wt(lead, agg(best))


def simulate(cands, own, leader, now, order_fn):
    """cands: list of (c, vals(list, None = unscored), is_pass). own[c] = set of worlds known before stage 2.
    Returns (cells, unknown_cells, dropped set)."""
    K = len(cands[0][1])
    vals = {c: list(v) for c, v, _ in cands}
    known = {c: [k in own.get(c, ()) for k in range(K)] for c, _, _ in cands}
    cells = unk = 0
    # the leader on every world
    lv = []
    for k in range(K):
        v = vals[leader][k]
        if not known[leader][k]:
            cells += 1
            if v is None:
                unk += 1
                v = NW   # unknown leader cell: pessimistic (a weaker bound)
        lv.append(v if v is not None else NW)
    lead = agg(lv)
    dropped = set()
    orders = {c: order_fn(c) for c, _, _ in cands}
    # world-major over each candidate's own order position (today: position == world index)
    for pos in range(K):
        for c, v, is_pass in cands:
            if c == leader or c in dropped:
                continue
            k = orders[c][pos]
            if known[c][k]:
                continue
            if not is_pass and pos + 1 <= K and cannot_beat(lead, [x if x is not None else now for x in vals[c]],
                                                             known[c], now):
                dropped.add(c)
                continue
            cells += 1
            if vals[c][k] is None:
                unk += 1
                vals[c][k] = now   # unknown: read as a win this turn (never helps a drop)
            known[c][k] = True
    return cells, unk, dropped


def main():
    rows = L.load(sys.argv[1:])
    DECKS = {"EE", "Stompy", "Merfolk", "Cyclone", "MBurn"}
    rows = [r for r in rows if r["vote"] is not None and r["deck"] in DECKS and r["opp"] in DECKS]
    data = []
    for r in rows:
        wc, played, ok = L.world_cands(r)
        if not ok:
            continue
        v = r["vote"]
        cands = [(x["c"], x["vals"], x["key"] == "<pass>") for x in v["cands"]
                 if not x["absent"] and len(x["vals"]) == 8]
        if len(cands) < 2 or played not in [c for c, _, _ in cands]:
            continue
        own = collections.defaultdict(set)
        for k, c in enumerate(wc):
            if c is not None:
                own[c].add(k)
        data.append((r, wc, played, cands, own))
    print(f"votes with a parsable 8-world table: {len(data)}")

    # ---- per-candidate leader model (stage-1 facts only) ----
    X, y, G, idx = [], [], [], []
    for di, (r, wc, played, cands, own) in enumerate(data):
        ws = r["worlds"]
        for c, vals, is_pass in cands:
            key = L.cand_key(r, c) or ""
            ownk = sorted(own.get(c, ()))
            own_wt = [ws[k]["wt"] for k in ownk]
            X.append([len(ownk), (sum(own_wt) / len(own_wt) - r["turn"]) if own_wt else 12.0,
                      (min(own_wt) - r["turn"]) if own_wt else 12.0, 1.0 if is_pass else 0.0,
                      1.0 if not L.material(key) else 0.0, len(L.material(key)), c, 1.0 if 0 in ownk else 0.0,
                      1.0 if key.startswith("land= ") or key.startswith("land= +") else 0.0, r["round"]])
            y.append(1 if c == played else 0)
            G.append(r["deal"])
            idx.append((di, c))
    p = L.cv_predict(X, y, G, k=5, l2=1.0)
    best = {}
    for (di, c), pp in zip(idx, p):
        if di not in best or pp > best[di][1]:
            best[di] = (c, pp)

    tot = collections.Counter()
    hit = collections.Counter()
    per_deck = collections.defaultdict(collections.Counter)
    bad = 0
    for di, (r, wc, played, cands, own) in enumerate(data):
        now = r["turn"]
        known_n = {c: len(own.get(c, ())) for c, _, _ in cands}
        L0 = sorted(known_n, key=lambda c: (-known_n[c], c))[0]
        ws = r["worlds"]
        table = lambda c: list(range(8))
        worst_stage1 = sorted(range(8), key=lambda k: (-ws[k]["wt"], k))
        s1order = lambda c: worst_stage1
        vals_of = {c: v for c, v, _ in cands}

        def oracle_order(c):
            v = vals_of[c]
            return sorted(range(8), key=lambda k: (-(v[k] if v[k] is not None else -1), k))
        arms = {
            "L0/table": (L0, table), "ORC/table": (played, table), "MOD/table": (best[di][0], table),
            "L0/s1": (L0, s1order), "MOD/s1": (best[di][0], s1order), "ORC/orc": (played, oracle_order),
        }
        res = {}
        for name, (ld, of) in arms.items():
            cells, unk, dropped = simulate(cands, own, ld, now, of)
            if played in dropped:
                bad += 1
            res[name] = (cells, unk)
            tot[name] += cells
            tot[name + ":unk"] += unk
            per_deck[r["deck"]][name] += cells
        if res["L0/table"][1] == 0:   # the replay of today's rule needed no cell the record lacks: a faithful subset
            tot["faith_n"] += 1
            for name in arms:
                tot["F:" + name] += res[name][0]
                tot["F:" + name + ":unk"] += res[name][1]
        hit["L0==played"] += (L0 == played)
        hit["MOD==played"] += (best[di][0] == played)
        tot["actual_n_score"] += r["n_score"]
    n = len(data)
    print(f"leader == the played candidate: today (most proposed) {hit['L0==played'] / n:.1%}, learned "
          f"{hit['MOD==played'] / n:.1%}  (per-candidate model AUC {L.auc(p, y):.3f})")
    print(f"sanity: played candidate dropped by a replayed bound in {bad} arm-decisions (must be 0)")
    base = tot["L0/table"]
    print(f"stage-2 cells, first pass, replayed (recorded n_score incl. rounds/re-scores: {tot['actual_n_score']}):")
    for name in ("L0/table", "MOD/table", "ORC/table", "L0/s1", "MOD/s1", "ORC/orc"):
        print(f"  {name:10s} cells {tot[name]:7d}  = {tot[name] / base:.3f}x today   (cells the record never scored: "
              f"{tot[name + ':unk']})")
    fb = tot["F:L0/table"]
    print(f"FAITHFUL subset ({tot['faith_n']} of {n} votes: today's rule replays with no missing cell):")
    for name in ("L0/table", "MOD/table", "ORC/table", "L0/s1", "MOD/s1", "ORC/orc"):
        print(f"  {name:10s} cells {tot['F:' + name]:7d}  = {tot['F:' + name] / max(1, fb):.3f}x today   "
              f"(missing cells read pessimistically: {tot['F:' + name + ':unk']})")
    print("per deck (MOD/s1 vs L0/table): " + ", ".join(
        f"{d} {c['MOD/s1'] / max(1, c['L0/table']):.3f}x (n={c['L0/table']})" for d, c in sorted(per_deck.items())))


if __name__ == "__main__":
    main()
