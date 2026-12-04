#!/usr/bin/env python3
"""Sensitivity bounds for the gauntlet-side gaps of control mode (true-1v1 scoping, 2026-12-04).

Re-scores a stage-2 results file (e.g. the v2 arm (d) `ee-v2-d-results.json`) under hypothetical corrections, using
`control_score.pair_terms` (chain form, the headline). No engine run. Two families:

* W-shift: EE's own kill round is later by delta in the pairs of a set of gauntlet decks (blocks by the gauntlet's
  creatures, its lifegain, its removal of EE's animated attackers). Locked pairs (D = inf) are unaffected by
  construction, since their term does not read W.
* Truncation: with probability p_d the gauntlet deck d answers EE's effect j (a counter on the spell, an
  enchantment / creature removal on the Wave), modelled as "no term from effect j onward" -- an UPPER bound on a
  single answer's value (EE's later effects are dropped too), with W unchanged.

Usage: python3 scripts/true1v1_bounds.py <results.json> <inventory.json>
"""
import json
import math
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import control_score as cs  # noqa: E402

FORM = "chain"
H = cs.DEFAULT_HORIZON


def p_seen(n, deck, seen):
    if n <= 0:
        return 0.0
    return 1.0 - math.comb(deck - n, seen) / math.comb(deck, seen)


def game_pairs(game):
    w = cs.censor_w(game.get("w"), H)
    eff = list(game.get("effects") or [])
    rounds = [int(e["round"]) for e in eff]
    for deck, recs in (game.get("gauntlet") or {}).items():
        for rec in recs:
            yield deck, w, rounds, cs._delays_of(rec, len(rounds), "lock"), eff, rec, bool(game.get("on_the_play"))


def score(results, w_shift=None, trunc=None):
    """w_shift: {deck: delta}; trunc: fn(deck, eff) -> (j, p) or None. Returns (E, race-win share)."""
    per_game = []
    races = []
    for g in results["games"]:
        by_deck, rby = {}, {}
        for deck, w, rounds, delays, eff, rec, play in game_pairs(g):
            ww = w + (w_shift or {}).get(deck, 0.0)
            e0 = min(cs.pair_terms(ww, rounds, delays, FORM))
            e = e0
            if trunc:
                t = trunc(deck, eff)
                if t is not None:
                    j, p = t
                    e1 = min(cs.pair_terms(ww, rounds[:j], delays[:j], FORM))
                    e = (1 - p) * e0 + p * e1
            by_deck.setdefault(deck, []).append(e)
            rby.setdefault(deck, []).append(1.0 if cs.race_win(e, rec.get("k"), play, H) else 0.0)
        per_game.append(cs.two_level_mean(by_deck)[0])
        races.append(cs.two_level_mean(rby)[0])
    return sum(per_game) / len(per_game), sum(races) / len(races)


def main():
    res = json.load(open(sys.argv[1]))
    inv = json.load(open(sys.argv[2]))
    decks = inv["decks"]
    creatures = inv["creatures"]  # key -> [ncreat, nonland, lands, size]
    base, base_r = score(res)
    print("baseline (chain): E %.3f  race %.3f" % (base, base_r))
    all1 = {d: 1.0 for d in decks}
    for dl in (0.5, 1.0, 2.0):
        e, r = score(res, w_shift={d: dl for d in decks})
        print("W + %.1f, every deck: E %.3f (%+.3f)  race %.3f" % (dl, e, e - base, r))
    cdecks = {d for d, v in creatures.items() if v[0] >= 12}
    for dl in (0.5, 1.0):
        e, r = score(res, w_shift={d: dl for d in cdecks})
        print("W + %.1f, the %d decks with >= 12 creatures: E %.3f (%+.3f)  race %.3f" % (dl, len(cdecks), e, e - base, r))
    lg = {d for d, v in decks.items() if v.get("lifegain", 0) >= 4}
    for dl in (0.5, 1.0):
        e, r = score(res, w_shift={d: dl for d in lg})
        print("W + %.1f, the %d decks with >= 4 lifegain cards: E %.3f (%+.3f)" % (dl, len(lg), e, e - base))

    def make_trunc(cls_list, which):
        def tr(deck, eff):
            n = sum(decks[deck].get(c, 0) for c in cls_list)
            if n == 0 or not eff:
                return None
            for j, e in enumerate(eff):
                kinds = e.get("kinds") or [e.get("kind")]
                if which(kinds, e):
                    r = int(e["round"])
                    size = sum(creatures[deck][2:3]) + creatures[deck][1]
                    return j, p_seen(n, size, 7 + r - 1)
            return None
        return tr

    first = lambda kinds, e: True  # noqa: E731
    wave_or_lock = lambda kinds, e: any(k in ("removal", "lock_piece") for k in kinds)  # noqa: E731
    lock = lambda kinds, e: "lock_piece" in kinds  # noqa: E731
    for name, cls_list, which in [
            ("counters answer EE's FIRST effect", ["counter"], first),
            ("ench/art removal answers the first Wave/lock effect", ["ench_art_removal"], wave_or_lock),
            ("creature removal answers the LOCK (Opalescence-animated Wave)", ["creature_removal", "sweeper"], lock),
            ("any of the three answers the first effect", ["counter", "ench_art_removal", "creature_removal",
                                                           "sweeper", "bounce"], first)]:
        e, r = score(res, trunc=make_trunc(cls_list, which))
        print("UPPER bound, %s (p = P(a copy seen by that round)): E %.3f (%+.3f)  race %.3f" % (name, e, e - base, r))
    e, r = score(res, trunc=lambda d, eff: (0, 1.0) if eff else None)
    print("ALL control removed (E = W): E %.3f (%+.3f)  race %.3f" % (e, e - base, r))


if __name__ == "__main__":
    main()
