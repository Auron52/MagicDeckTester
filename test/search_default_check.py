#!/usr/bin/env python3
"""SEARCH-BACKED RESOLUTION DEFAULTS (--search-defaults) -- protocol check on real reference positions.

The play viewer passes --search-defaults, under which a Ponder order / shuffle, a Preordain scry and a Brainstorm
put-back frame default to the answer the SHIPPED search values best from the state each answer leaves, valued on
blind samples of the unknown library (main.cpp ClaudePlayHarness::search_defaults; tools/play/DECISIONS.md, the
`scry` / `reorder` and Brainstorm `dig` rows). USER 2026-12-13, on the Donate references: "A lot of the
recommendations in Donate games don't make sense for Ponder, Preordain or Brainstorm."

For each position below (a frame of a committed reference, found by its type, turn and cards) this walks the
reference's own recorded picks in one persistent child and checks:
  * WITH the flag: the frame says default_source "search", its static_default is the provider's rule (the default
    the user was shown when he played it), and its heuristic_default is the expected search answer;
  * WITHOUT the flag: the frame is the old one -- heuristic_default is the static rule, no disclosure;
  * the whole walk WITH the flag still reproduces the reference's recorded result (a recorded pick never reads a
    default).

Expected answers are the search's at the deck's play settings with the default sample count; they are a pinned
measurement, so an engine change that moves the search's valuation may move them -- re-derive them then (run with
--print) rather than loosening the check.

Usage:  python3 test/search_default_check.py [--print]     (MTG_BIN overrides the binary)
"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "test"))
import viewer_protocol_check as vpc          # noqa: E402
import combo_off_replay_hunt as hunt         # noqa: E402

THREADS = os.environ.get("MTG_SEARCH_DEFAULT_THREADS", "2")

# (reference, frame type, turn, cards that identify the frame, expected search default label, expected static label)
# `cards` = the looked-at names (scry / reorder) or the sorted hand names (a put-back frame).
CASES = [
    # Ponder over Island, Island, Ponder on T2 (s3): the static rule keeps all three on top.
    ("references/Donate/claude_s3_gi2.json", "reorder", 2, ["Island", "Island", "Ponder"], None,
     "Top: Island, Island, Ponder"),
    # Preordain's scry 2 over Toxic Deluge, Gitaxian Probe on T3 (s6): the static rule keeps both on top.
    ("references/Donate/claude_s6_gi5.json", "scry", 3, ["Toxic Deluge", "Gitaxian Probe"], None,
     "Top: Toxic Deluge, Gitaxian Probe"),
    # Brainstorm's first put-back on T3 (s8): the static rule (Donate's PutBackRanking) puts Gitaxian Probe on top
    # and Illusions of Grandeur second.
    ("references/Donate/claude_s8_gi7.json", "dig:Brainstorm (put back: top)", 3,
     sorted(["Gitaxian Probe", "Gitaxian Probe", "Illusions of Grandeur", "Preordain", "Preordain", "Toxic Deluge"]),
     None, "Gitaxian Probe"),
]


def label(d, k):
    if k is None:
        return None
    if d.get("type") == "dig":
        ex = d.get("examined") or []
        return ex[k].get("name") if 0 <= k < len(ex) else str(k)
    opts = d.get("options") or []
    return opts[k]["label"] if 0 <= k < len(opts) else str(k)


def matches(d, ftype, turn, cards):
    if d.get("turn") != turn:
        return False
    if ftype.startswith("dig:"):
        return d.get("type") == "dig" and d.get("source") == ftype[4:] \
            and sorted(x["name"] for x in d["me"]["hand"]) == cards
    return d.get("type") == ftype and [x["name"] for x in d.get("looked", [])] == cards


def walk(c, flag, want):
    """Walk the recorded picks; return (the matched frame or None, the final result or None)."""
    hunt.DECK, hunt.PROF = c["deck"], c["prof"]
    extra = list(c["side"] or []) + (["--search-defaults"] if flag else [])
    s = hunt.Session(c["seed"], c["gi"], c["force"], extra, c["mt"],
                     env_extra={"MTG_SEARCH_DEFAULT_THREADS": THREADS})
    found, result = None, None
    res = c["resolved"]
    try:
        for i in range(len(res) + 1):
            kind, obj = s.read()
            if kind == "result":
                result = obj
                break
            if kind != "decision":
                break
            if found is None and want(obj):
                found = obj
            if i >= len(res):
                break
            s.send(res[i])
    finally:
        s.close()
    return found, result


def main():
    show = "--print" in sys.argv[1:]
    fails = 0
    for ref, ftype, turn, cards, want_search, want_static in CASES:
        c = {}
        ok, kind, detail = vpc.check_reference(os.path.join(ROOT, ref), collect=c)
        if not ok:
            print("FAIL %s: the reference does not replay (%s: %s)" % (ref, kind, detail))
            fails += 1
            continue
        pred = lambda d: matches(d, ftype, turn, cards)   # noqa: E731
        on, res_on = walk(c, True, pred)
        off, _ = walk(c, False, pred)
        tag = "%s %s T%d %s" % (os.path.basename(ref), ftype, turn, cards)
        if on is None or off is None:
            print("FAIL %s: frame not reached (flag on: %s, off: %s)" % (tag, on is not None, off is not None))
            fails += 1
            continue
        got = label(on, on.get("heuristic_default"))
        st = label(on, on.get("static_default"))
        old = label(off, off.get("heuristic_default"))
        print("%s: search default = %s | static = %s | values = %s" % (tag, got, st, on.get("search_values")))
        problems = []
        if on.get("default_source") != "search":
            problems.append("no search disclosure on the flagged frame")
        if st != want_static or old != want_static:
            problems.append("static default %r / unflagged %r != %r" % (st, old, want_static))
        if "default_source" in off or "search_values" in off:
            problems.append("the unflagged frame carries the disclosure")
        if want_search is not None and got != want_search and not show:
            problems.append("search default %r != expected %r" % (got, want_search))
        recorded = __import__("json").load(open(os.path.join(ROOT, ref)))
        if res_on is None or res_on.get("win_turn") != recorded.get("win_turn") \
                or bool(res_on.get("won")) != bool(recorded.get("won")):
            problems.append("flagged walk result %s != recorded win_turn %s" % (
                None if res_on is None else res_on.get("win_turn"), recorded.get("win_turn")))
        for p in problems:
            print("  FAIL: " + p)
        fails += 1 if problems else 0
    print("search_default_check: %s" % ("PASS" if fails == 0 else "%d FAIL" % fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
