#!/usr/bin/env python3
"""Unit test of scripts/play_invariants.py's per-type frame checks and replies (no engine run).

The fixtures are trimmed copies of real frames from Recursion's verify_deck run (2026-12-28): a `gy_order` frame
(seed 7001 gi 0, decision 16: Fateful Showdown + Krovikan Horror arriving together) and a `rummage` frame (seed 8001
gi 0, decision 32: Cavalier of Flame, one hand card). Each check must pass the real frame and catch a broken copy.

    python3 test/play_invariants_test.py
"""
import copy
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "scripts"))
import play_invariants as pi  # noqa: E402

FAILS = []


def expect(cond, what):
    if not cond:
        FAILS.append(what)
        print("FAIL:", what)


GY = {
    "decision_index": 16, "type": "gy_order", "source": "Graveyard order (bottom first)", "turn": 3,
    "away_zone": "graveyard",
    "looked": [{"name": "Krovikan Horror", "is_land": False}, {"name": "Fateful Showdown", "is_land": False}],
    "heuristic_default": 0,
    "options": [
        {"index": 0, "label": "Put next into the graveyard: Krovikan Horror", "shuffle": False,
         "top": ["Krovikan Horror"], "away": ["Fateful Showdown"]},
        {"index": 1, "label": "Put next into the graveyard: Fateful Showdown", "shuffle": False,
         "top": ["Fateful Showdown"], "away": ["Krovikan Horror"]},
    ],
}
RUM = {
    "decision_index": 32, "type": "rummage", "source": "Cavalier of Flame", "turn": 8, "max_puts": 1, "ai_set": [],
    "candidates": [{"index": 0, "def": False, "name": "Krovikan Horror"}],
}


def broken(base, mutate):
    d = copy.deepcopy(base)
    mutate(d)
    return d


# both types are known and checked
expect("gy_order" in pi.KNOWN_TYPES and "rummage" in pi.KNOWN_TYPES, "gy_order / rummage in KNOWN_TYPES")
expect(set(pi.FRAME_CHECKS) == {"gy_order", "rummage"}, "FRAME_CHECKS covers gy_order and rummage")

# gy_order: the real frame is clean, its reply is the default index
expect(pi.check_gy_order(GY) == [], "real gy_order frame passes: %s" % pi.check_gy_order(GY))
expect(pi.reply_for(GY) == [0], "gy_order reply follows heuristic_default")
expect(pi.reply_for(broken(GY, lambda d: d.update(heuristic_default=1))) == [1], "gy_order reply = default 1")
expect(pi.check_gy_order(broken(GY, lambda d: d["options"].pop())), "gy_order missing an option is caught")
expect(pi.check_gy_order(broken(GY, lambda d: d.update(heuristic_default=2))), "gy_order default out of range caught")
expect(pi.check_gy_order(broken(GY, lambda d: d.update(away_zone="bottom"))), "gy_order wrong zone caught")
expect(pi.check_gy_order(broken(GY, lambda d: (d["looked"].pop(), d["options"].pop()))),
       "gy_order asked for a single card caught")
expect(pi.check_gy_order(broken(GY, lambda d: d["options"][1].update(top=["Krovikan Horror"]))),
       "gy_order option naming the wrong card caught")

# rummage: the real frame is clean; the reply is one 0/1 per candidate from `def`
expect(pi.check_rummage(RUM) == [], "real rummage frame passes: %s" % pi.check_rummage(RUM))
expect(pi.reply_for(RUM) == [0], "rummage reply = def flags")
three = broken(RUM, lambda d: d.update(max_puts=3, ai_set=[0, 2], candidates=[
    {"index": 0, "def": True, "name": "Mountain"}, {"index": 1, "def": False, "name": "Firestorm"},
    {"index": 2, "def": True, "name": "Mountain"}]))
expect(pi.check_rummage(three) == [], "3-card rummage with a 2-card AI subset passes")
expect(pi.reply_for(three) == [1, 0, 1], "rummage reply supplies one int per candidate")
expect(pi.check_rummage(broken(three, lambda d: d.update(max_puts=1))), "ai_set larger than max_puts caught")
expect(pi.check_rummage(broken(three, lambda d: d["candidates"][1].update({"def": True}))),
       "def flag disagreeing with ai_set caught")
expect(pi.check_rummage(broken(three, lambda d: d.update(ai_set=[0, 0]))), "duplicate ai_set index caught")
expect(pi.check_rummage(broken(three, lambda d: d.update(ai_set=[5]))), "ai_set index out of range caught")
expect(pi.check_rummage(broken(RUM, lambda d: d.update(candidates=[]))), "rummage with no candidates caught")

print("play_invariants_test: %s" % ("FAIL (%d)" % len(FAILS) if FAILS else "OK"))
sys.exit(1 if FAILS else 0)
