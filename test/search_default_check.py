#!/usr/bin/env python3
"""SEARCH-BACKED RESOLUTION DEFAULTS (--search-defaults) -- protocol check on real reference positions.

Under --search-defaults (the eager form; the play viewer's /api/search-default route passes it, its frames pass
--search-defaults-defer -- see test/viewer_search_default_async_check.py) a Ponder order / shuffle, a Preordain scry and a Brainstorm
put-back frame default to the answer the SHIPPED search values best from the state each answer leaves, valued on
blind samples of the unknown library (main.cpp ClaudePlayHarness::search_defaults; tools/play/DECISIONS.md, the
`scry` / `reorder` and Brainstorm `dig` rows). USER 2026-12-13, on the Donate references: "A lot of the
recommendations in Donate games don't make sense for Ponder, Preordain or Brainstorm."

For each position below (a frame of a committed reference, found by its type, turn and cards) this walks the
reference's own recorded picks to it (unflagged), then asks the engine for that frame once per arm and checks:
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
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "test"))
import viewer_protocol_check as vpc          # noqa: E402
import combo_off_replay_hunt as hunt         # noqa: E402

MTG = os.environ.get("MTG_BIN", os.path.join(ROOT, "build", "Release", "mtg"))

THREADS = os.environ.get("MTG_SEARCH_DEFAULT_THREADS", "2")

# (reference, frame type, turn, cards that identify the frame, expected search default label, expected static label)
# `cards` = the looked-at names (scry / reorder) or the sorted hand names (a put-back frame).
CASES = [
    # Static labels are the frame's own default before the search answers. Since USER 2026-12-15 (asked "Donate tie
    # fallback: generic rule vs keep buckets?": "Is this just for the viewer? If so, yes we should use the keep
    # buckets.") a Donate Ponder / Preordain frame's static default is the KEEP BUCKETS' disposition
    # (DonateProvider::HumanLookDefault; docs/design/donate-keep-buckets.md section 2) and a Brainstorm second slot whose
    # default card the human already used falls back along the bucket ranking (HumanPutBackRankedFallback). The first
    # four pins moved then (the old generic-rule labels are in each comment); each new label is the bucket pick.
    #
    # Ponder over Illusions of Grandeur, Thoughtseize, Innocent Blood on T4 (s10; hand Donate, Illusions x2, Treasure
    # Cruise): Illusions is held (a looked copy is fodder), Thoughtseize is fodder, Innocent Blood is fodder with no
    # Persecutor -> no open bucket is filled -> shuffle. (Generic rule: keep all three, Illusions first -- which the
    # search overruled by ~1.25 turns; it now agrees with the static pick.)
    ("references/Donate/claude_s10_gi9.json", "reorder", 4,
     ["Illusions of Grandeur", "Thoughtseize", "Innocent Blood"], "Shuffle them away", "Shuffle them away"),
    # Preordain's scry 2 over Toxic Deluge, Donate on T5 (s10, a second Donate already in hand): a held Donate makes the
    # looked one fodder, Deluge is fodder with no Persecutor -> both to the bottom. (Generic: keep both.)
    ("references/Donate/claude_s10_gi9.json", "scry", 5, ["Toxic Deluge", "Donate"], "All to bottom",
     "All to bottom"),
    # Brainstorm's SECOND put-back on T2 (s10) after the user put Thoughtseize (the rule's deeper card) on top: the
    # most expendable card left by the bucket ranking is Innocent Blood (a kill spell with no Persecutor). (Generic
    # fallback: the first examined card, Flooded Strand, which the search overruled with Treasure Cruise; Cruise does
    # not beat Innocent Blood convincingly, so the bucket pick stands.)
    ("references/Donate/claude_s10_gi9.json", "dig:Brainstorm (put back: second)", 2,
     sorted(["Brainstorm", "Flooded Strand", "Innocent Blood", "Ponder", "Thoughtseize", "Treasure Cruise"]),
     "Innocent Blood", "Innocent Blood"),
    # Preordain's scry over Toxic Deluge, Gitaxian Probe on T3 (s6): Probe fills the cantrip bucket, Deluge is fodder.
    # (Generic: keep both.) Every option realises T5 on every sample, so the rule's pick stands.
    ("references/Donate/claude_s6_gi5.json", "scry", 3, ["Toxic Deluge", "Gitaxian Probe"],
     "Top: Gitaxian Probe  (rest to bottom)", "Top: Gitaxian Probe  (rest to bottom)"),
    # Added 2026-12-15 -- a Ponder KEEP in bucket order (s3 T8, looked Donate, Abyssal Persecutor, Flooded Strand):
    # the Persecutor stands in for the missing Illusions (bucket 1) above Donate (bucket 2), then the land. (Generic:
    # look order, Donate first.)
    ("references/Donate/claude_s3_gi2.json", "reorder", 8,
     ["Donate", "Abyssal Persecutor", "Flooded Strand"], None,
     "Top: Abyssal Persecutor, Donate, Flooded Strand"),
    # Added 2026-12-15 -- Preordain over Thoughtseize, Preordain on T3 (s10): the buckets keep the cantrip and bottom
    # Thoughtseize (generic: keep both); the USER bottomed both.
    ("references/Donate/claude_s10_gi9.json", "scry", 3, ["Thoughtseize", "Preordain"], None,
     "Top: Preordain  (rest to bottom)"),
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


def stateless(c, picks, flag):
    """One stateless engine run over `picks`: ('decision', frame) at the first unanswered frame, or ('result', obj).
    Recorded picks are CONSUMED (no default is computed for them), so only the emitted frame pays for the search."""
    argv = [MTG, c["deck"], "--claude-play", "--seed", str(c["seed"]), "--game-index", str(c["gi"]),
            "--max-turns", str(c["mt"]), "--depth", "0", "--profile", c["prof"],
            "--choices", ",".join(str(p) for p in picks)]
    if c["force"] is not None:
        argv += ["--force-mulligan", c["force"]]
    argv += list(c["side"] or [])
    if flag:
        argv += ["--search-defaults"]
    env = dict(os.environ)
    env.update(hunt.REPLAY_ENV)
    env["MTG_SEARCH_DEFAULT_THREADS"] = THREADS
    out = subprocess.run(argv, capture_output=True, text=True, cwd=ROOT, env=env).stdout
    r = hunt.result_of(out)
    if isinstance(r, dict):
        return "result", r
    return "decision", hunt.decision_of(out)


def find_prefix(c, want):
    """Walk the recorded picks (unflagged, one persistent child); the pick prefix that reaches the wanted frame."""
    hunt.DECK, hunt.PROF = c["deck"], c["prof"]
    s = hunt.Session(c["seed"], c["gi"], c["force"], list(c["side"] or []), c["mt"])
    res = c["resolved"]
    try:
        for i in range(len(res) + 1):
            kind, obj = s.read()
            if kind != "decision":
                return None
            if want(obj):
                return list(s.picks)
            if i >= len(res):
                return None
            s.send(res[i])
    finally:
        s.close()
    return None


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
        prefix = find_prefix(c, pred)
        on = off = res_on = None
        if prefix is not None:
            k_on, on = stateless(c, prefix, True)
            k_off, off = stateless(c, prefix, False)
            on = on if k_on == "decision" and isinstance(on, dict) else None
            off = off if k_off == "decision" and isinstance(off, dict) else None
            k_res, res_on = stateless(c, c["resolved"], True)
            res_on = res_on if k_res == "result" else None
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
