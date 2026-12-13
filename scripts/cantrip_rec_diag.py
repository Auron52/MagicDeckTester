#!/usr/bin/env python3
"""CANTRIP RECOMMENDATION DIAGNOSIS -- for every scry / reorder (Ponder) / Brainstorm put-back frame of a deck's
references: the viewer default the user was shown (`heuristic_default`), the user's choice, and what the SHIPPED
autonomous search does from the main-phase frame that cast the cantrip (a `--choices-then-auto` hand-off there, the
real resolution's disposition read off MTG_PONDER_TRACE / MTG_SCRY_TRACE).

The search's pick is reported only when, from that board, it resolves the SAME cantrip over the SAME looked cards (a
Ponder / Preordain look) or the SAME post-draw hand (a Brainstorm) on that turn; otherwise the column says what it did
first instead. The hand-off is the clairvoyant shipped engine (the suite's), unless --blind-salt is given.

Usage:
    python3 scripts/cantrip_rec_diag.py references/Donate [--blind-salt K] [--json out.json]
"""
import argparse
import glob
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "test"))
import viewer_protocol_check as vpc          # noqa: E402
import combo_off_replay_hunt as hunt         # noqa: E402

MTG = os.environ.get("MTG_BIN", os.path.join(ROOT, "build", "Release", "mtg"))
TRACE_RE = re.compile(r"^\[(ponder-trace|scry-trace|putback-trace)\] T(\d+) (.*)$")


def is_cantrip(d):
    t = d.get("type")
    return t in ("scry", "reorder") or (t == "dig" and "(put back:" in (d.get("source") or ""))


def label(d, k):
    if k is None:
        return "-"
    if d.get("type") == "dig":
        ex = d.get("examined") or []
        if 0 <= k < len(ex):
            e = ex[k]
            return e.get("name") if isinstance(e, dict) else str(e)
        return str(k)
    opts = d.get("options") or []
    return opts[k]["label"] if 0 <= k < len(opts) else str(k)


def walk(c, search_defaults=False, env_extra=None):
    """Replay the resolved pick stream in one persistent child; return [(prefix, frame)] for every frame.
    With search_defaults the child runs --search-defaults, so every cantrip frame carries the search's default."""
    hunt.DECK, hunt.PROF = c["deck"], c["prof"]
    extra = list(c["side"] or []) + (["--search-defaults"] if search_defaults else [])
    s = hunt.Session(c["seed"], c["gi"], c["force"], extra, c["mt"], env_extra=env_extra)
    frames = []
    res = c["resolved"]
    try:
        for i in range(len(res) + 1):
            kind, obj = s.read()
            if kind != "decision":
                break
            frames.append((list(s.picks), obj))
            if i >= len(res):
                break
            s.send(res[i])
    finally:
        s.close()
    return frames


def hand_off(c, prefix, env_extra):
    argv = [MTG, c["deck"], "--claude-play", "--seed", str(c["seed"]), "--game-index", str(c["gi"]),
            "--max-turns", str(c["mt"]), "--profile", c["prof"],
            "--choices", ",".join(str(p) for p in prefix), "--choices-then-auto"]
    if c["force"] is not None:
        argv += ["--force-mulligan", c["force"]]
    if c["side"]:
        argv += list(c["side"])
    env = dict(os.environ)
    env.update(hunt.REPLAY_ENV)
    env.update(env_extra)
    p = subprocess.run(argv, capture_output=True, text=True, cwd=ROOT, env=env)
    res = hunt.result_of(p.stdout)
    return p.stderr, (res or {}).get("win_turn") if isinstance(res, dict) else None


def names(s):
    return [x for x in s.split(",") if x]


def search_pick(stderr, d):
    """The first real resolution of this cantrip on this turn in the hand-off's trace."""
    turn = d["turn"]
    t = d["type"]
    for ln in stderr.splitlines():
        m = TRACE_RE.match(ln)
        if not m or int(m.group(2)) != turn:
            continue
        tag, rest = m.group(1), m.group(3)
        if t == "reorder" and tag == "ponder-trace":
            looked = re.search(r"looked=\[([^\]]*)\]", rest).group(1)
            chose = re.search(r"chose=(SHUFFLE|\[[^\]]*\])", rest).group(1)
            want = [c["name"] for c in d["looked"]]
            if names(looked) != want:
                return "(other Ponder look: %s)" % looked
            return "Shuffle" if chose == "SHUFFLE" else "Top: " + ", ".join(names(chose[1:-1]))
        if t == "scry" and tag == "scry-trace" and " real=1 " in " " + rest + " ":
            looked = re.search(r"looked=\[([^\]]*)\]", rest).group(1)
            top = re.search(r"top=\[([^\]]*)\]", rest).group(1)
            want = [c["name"] for c in d["looked"]]
            if names(looked) != want:
                return "(other scry look: %s)" % looked
            idx = [int(x) for x in names(top)]
            return ("Top: " + ", ".join(want[i] for i in idx)) if idx else "All to bottom"
        if t == "dig" and tag == "putback-trace" and "real=1" in rest:
            hand = re.search(r"hand=\[([^\]]*)\]", rest).group(1)
            back = re.search(r"back=\[([^\]]*)\]", rest).group(1)
            want = sorted(c["name"] for c in d["me"]["hand"])
            if sorted(names(hand)) != want:
                return "(other put-back hand: %s)" % hand
            return "top=%s second=%s" % tuple((names(back) + ["?", "?"])[:2])
    return "(no such resolution on T%d)" % turn


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("refdir")
    ap.add_argument("--blind-salt", type=int, default=None)
    ap.add_argument("--json", default=None)
    ap.add_argument("--only", default=None, help="comma list of reference stems")
    ap.add_argument("--no-handoff", action="store_true", help="skip the shipped-search hand-off column")
    ap.add_argument("--no-search-defaults", action="store_true", help="skip the --search-defaults walk")
    args = ap.parse_args()
    rows = []
    for path in sorted(glob.glob(os.path.join(args.refdir, "claude_s*_gi*.json"))):
        stem = os.path.basename(path)[:-5]
        if args.only and stem not in args.only.split(","):
            continue
        c = {}
        ok, kind, detail = vpc.check_reference(path, collect=c)
        print("%s: replay %s (%s)" % (stem, kind, detail[:120]), file=sys.stderr)
        frames = walk(c)
        sd = {}
        if not args.no_search_defaults:
            for _p, d in walk(c, search_defaults=True):
                if is_cantrip(d):
                    sd[d.get("decision_index"), d.get("source")] = d
        last_main = None
        cache = {}
        for prefix, d in frames:
            if d.get("type") == "main_phase":
                last_main = prefix
                continue
            if not is_cantrip(d) or last_main is None:
                continue
            key = tuple(last_main)
            if args.no_handoff:
                cache[key] = ("", None)
            if key not in cache:
                env = {"MTG_PONDER_TRACE": "1", "MTG_SCRY_TRACE": str(d["turn"])}
                if args.blind_salt is not None:
                    env.update({"MTG_SEARCH_BLIND_UNKNOWN": "1", "MTG_SEARCH_BLIND_SALT": str(args.blind_salt)})
                cache[key] = hand_off(c, last_main, env)
            stderr, win = cache[key]
            chosen = c["resolved"][len(prefix)] if len(prefix) < len(c["resolved"]) else None
            row = {"ref": stem, "di": d.get("decision_index"), "turn": d["turn"], "type": d["type"],
                   "source": d.get("source"),
                   "looked": [x["name"] for x in d.get("looked", [])],
                   "hand": [x["name"] for x in d["me"]["hand"]],
                   "default": label(d, d.get("heuristic_default")), "user": label(d, chosen),
                   "search": search_pick(stderr, d) if not args.no_handoff else "-", "search_win_turn": win}
            sdd = sd.get((d.get("decision_index"), d.get("source")))
            if sdd is not None:
                row["search_default"] = label(sdd, sdd.get("heuristic_default"))
                row["search_default_source"] = sdd.get("default_source", "static")
                row["search_values"] = sdd.get("search_values")
                row["static_default_check"] = label(sdd, sdd.get("static_default"))
            rows.append(row)
            print("%s di=%s T%d %s %s | default=%s | user=%s | search-default=%s [%s] %s | handoff=%s (win T%s)" % (
                stem, row["di"], row["turn"], row["type"], row["source"], row["default"], row["user"],
                row.get("search_default"), row.get("search_default_source"), row.get("search_values"),
                row["search"], win))
            sys.stdout.flush()
    if args.json:
        with open(args.json, "w") as fh:
            json.dump(rows, fh, indent=1)
    return 0


if __name__ == "__main__":
    sys.exit(main())
