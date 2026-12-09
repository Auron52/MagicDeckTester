#!/usr/bin/env python3
"""Per-game reference benchmark: the SHIPPED search replayed on every saved reference game.

For each `references/<Deck>/claude_s*_gi*.json` (a hand-played, user-owned ground-truth game),
reconstruct that game's EXACT opening hand on the autonomous engine via `--force-mulligan`, run the
shipped play policy, and print the search's win turn beside the human's saved one. Flags every game
where the search FALLS SHORT (wins later than the human, or does not win at all).

    scripts/ref_bench.py                      # every reference deck
    scripts/ref_bench.py --deck knights burn  # a subset (deck_registry slugs)
    scripts/ref_bench.py --suboptimal         # also references/suboptimal/<Deck>/ (known-slow targets)
    scripts/ref_bench.py --suboptimal --require-beat   # fail unless the search STRICTLY beats each one

WHY --force-mulligan IS NOT OPTIONAL. A bare re-run mulligans autonomously, so it plays a DIFFERENT
opening hand than the human did and the win-turn difference measures mulligan policy, not play. Over
half the references keep after at least one mulligan, so this is the dominant confound. Forcing the
reference's recorded (count, bottomed card numbers) isolates PLAY, which is what "how does the search
do on the references" asks. Every game's reconstruction is CHECKED against the reference's recorded
opening hand (see --no-verify-hands); a mismatch is reported as HAND-MISMATCH and its row is not
trusted.

POLICY. `--depth` is omitted by default so the engine uses the deck's committed value_play policy --
the thing that actually ships. Passing an explicit --depth requires --ignore-play-profile, which this
script then adds automatically.

ONE PROCESS. Every reference game of every deck runs as a single pooled `mtg --batch` (see
run_pooled). It used to be one `mtg` per game, which made the bench's cost scale with the deck's
SIDECARS rather than its games -- each process re-loaded Mirrorwing's 256 MB keep-model bincache,
~700 MB RSS apiece, and OOM-killed the box at --threads 24. Pooled, that load happens once.

Decks come from scripts/deck_registry.py (discovery, no list to maintain): a reference folder is
matched to its deck folder by slug, so `references/Mirrorwing_Dragon/` finds `decks/Mirrorwing Dragon/`.
"""
import argparse, glob, json, os, re, subprocess, sys, tempfile


sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import deck_registry

MTG = os.environ.get("MTG_BIN", "build/Release/mtg")   # MTG_BIN: bench a specific binary (an A/B's old arm)


def ref_dirs(root):
    """-> [(slug, refdir)] for every reference folder holding claude_s*_gi*.json.

    MIRRORS THE DECK LAYOUT. `references/<Deck>/` holds the games played on the list that currently
    ships, and `references/<Deck>/<Variant>/` holds the games played on an archived list -- exactly
    as `decks/<Deck>/<Variant>/` holds that list itself, and keyed the same way
    (`<deck>_<variant>`), so a variant reference folder resolves to its own deck through ordinary
    discovery with nothing to hand-maintain.

    This REPLACES deck_registry.REFERENCE_DECK, which could only name ONE list per folder. That was
    the defect: when a deck's shipping list is replaced, its folder keeps accumulating references
    for the NEW list beside the old ones, and no single folder->deck binding can describe a mixture.
    Mirrorwing hit exactly that -- 9 games on the shipping list sat in a folder bound to the
    archived v1 list, so every one of them benched against cards that were never in the deck they
    were played on, and the rows silently reported as HAND-MISMATCH shortfalls.

    `references/suboptimal/` is a ROOT, not a deck, so it is skipped here: its decks live one level
    deeper and are reached by passing it as `root` (--suboptimal)."""
    out = []
    for d in sorted(glob.glob(os.path.join(root, "*"))):
        if not os.path.isdir(d):
            continue
        base = deck_registry.slug(os.path.basename(d))
        if os.path.basename(d) in ("suboptimal", "duel"):   # roots, not decks (duel: duel-references.md 5.2)
            continue
        if glob.glob(os.path.join(d, "claude_s*_gi*.json")):
            out.append((base, d))
        for sub in sorted(glob.glob(os.path.join(d, "*"))):
            if not os.path.isdir(sub):
                continue
            if glob.glob(os.path.join(sub, "claude_s*_gi*.json")):
                out.append(("%s_%s" % (base, deck_registry.slug(os.path.basename(sub))), sub))
    return out


def expected_hand(ref):
    """Multiset of card numbers the reference actually opened with, or None if not recorded.

    The kept hand is the last `mulligan` decision the human answered 1 to; the bottomed cards are the
    top-level `mulligan.bottom` (card NUMBERS, not hand indices -- what --force-mulligan consumes)."""
    kept = None
    for d in ref.get("decisions", []):
        dec = d.get("decision", {})
        if dec.get("type") == "mulligan" and d.get("chosen") == 1:
            kept = [c.get("num") for c in (dec.get("hand") or []) if isinstance(c, dict)]
    if not kept or any(n is None for n in kept):
        return None
    hand = list(kept)
    for n in (ref.get("mulligan") or {}).get("bottom") or []:
        if n in hand:
            hand.remove(n)
    return sorted(hand)


# ---- the POOLED RUN -----------------------------------------------------------------------
#
# ONE `mtg --batch` for every reference game of every deck, not one `mtg` per game. Both reasons the
# repo's pooling rule gives apply here, and a third that is specific to this bench:
#
#   * MEMORY. Each process independently loads the deck's sidecars. Mirrorwing's exhaustive keep
#     model is a 256 MB bincache -> ~700 MB RSS per process; at --threads 24 that is ~17 GB, which
#     OOM-killed the box. Pooled, the whole 9-game run peaks at 719 MB -- the SAME 719 MB, because
#     one process loads it once. Memory now sits flat in the thread count instead of scaling with it.
#   * WALL CLOCK. That load was also ~3 s of every ~3.3 s game. Pooled, the 9 Mirrorwing references
#     run in 1.97 s total -- less than ONE game cost before.
#   * UTILISATION. `--batch` is the only route that reports `[batch] heartbeat: N/M workers busy`
#     and a SLOW-GAME repro. A loop of subprocesses has no utilisation signal at all.
#
# Requires the manifest's per-job "force_mulligan" (see BatchRunner Job::fm_count). Before that
# existed this bench structurally COULD NOT pool: forcing a recorded hand was CLI-only, and each
# reference game needs its own spec.
JOB_RE = re.compile(r"^(\S+): played=(\d+) avg=([\d.]+)")


def job_name(slug, g):
    """Unique per (deck, reference game) -- the key that maps a pooled result back to its row."""
    return "%s__%s" % (slug, g["name"][:-5] if g["name"].endswith(".json") else g["name"])


def recording_job_fields(g):
    """Batch-job fields that replay a reference under the rules it was recorded with (the manifest
    twins of viewer_protocol_check.recording_rule_args' --legacy-passive-opponent-lands and
    --legacy-shared-shuffle-ordinal)."""
    j = {}
    if not g["opponent_land_model"]:
        j["legacy_passive_opponent_lands"] = True
    if not g["opponent_shuffle_ordinal"]:
        j["legacy_shared_shuffle_ordinal"] = True
    return j


def run_pooled(entries, args, trace_dir):
    """Run EVERY collected game of EVERY deck as one pooled batch. -> {job_name: win_turn|None|"ERR"}.

    A job is one reference game: games=1, seed=<recorded>, game_index=<recorded gi>. That reproduces
    the old single-run `--seed S --game-index N` form exactly, because the batch runner computes
    global_gi = game_index + i and the shuffle seed = seed + i, with i=0 for a one-game job.

    `depth` is OMITTED unless asked, so each job falls to its deck's committed value_play (or the
    built-in d5) -- the policy that actually ships. ParseJob resolves that per job, so decks with
    different committed policies pool together without any of them being coerced to a shared one.
    """
    jobs = []
    for e in entries:
        for g in e["games"]:
            mull = g["mull"]
            j = {"name": job_name(e["deck"], g),
                 "deck": e["deck_obj"].deck_file,
                 "profile": e["deck_obj"].profile,
                 "games": 1, "seed": g["seed"], "game_index": g["gi"],
                 "max_turns": args.max_turns,
                 "force_mulligan": "%d:%s" % (mull.get("count", 0),
                                              ",".join(str(x) for x in (mull.get("bottom") or [])))}
            j.update(recording_job_fields(g))
            if args.depth is not None:
                # A reference deck may carry an ENABLED value_play lock; an explicit depth must
                # bypass it, exactly as --depth + --ignore-play-profile did on the CLI.
                j["depth"] = args.depth
                j["ignore_play_profile"] = True
            jobs.append(j)
    if not jobs:
        return {}

    mpath = os.path.join(trace_dir or tempfile.gettempdir(), "ref_bench.manifest.json")
    os.makedirs(os.path.dirname(mpath) or ".", exist_ok=True)
    with open(mpath, "w") as fh:
        json.dump({"jobs": jobs}, fh, indent=1)
    cmd = [MTG, "--batch", mpath]
    if args.threads:
        cmd += ["--threads", str(args.threads)]
    if trace_dir:
        cmd += ["--game-trace-dir", trace_dir]
    print("pooled batch: %d reference games in ONE process (threads=%s)"
          % (len(jobs), args.threads or "auto"))
    sys.stdout.flush()
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode != 0:
        sys.stderr.write(p.stdout[-3000:] + p.stderr[-3000:])
        sys.exit("ref_bench: pooled batch failed rc=%d" % p.returncode)

    out = {}
    for line in p.stdout.splitlines():
        m = JOB_RE.match(line.strip())
        if not m:
            continue
        played, v = int(m.group(2)), float(m.group(3))
        # played=0 means the game was VOIDED (work ceiling) -- not a loss, and not a valid row.
        out[m.group(1)] = "ERR" if played == 0 else (
            None if v >= args.max_turns + 1 - 1e-9 else int(round(v)))
    missing = [j["name"] for j in jobs if j["name"] not in out]
    if missing:
        sys.stderr.write("PARSE-FAIL: %d job(s) produced no result line: %s\n"
                         % (len(missing), " ".join(missing[:8])))
    return out


def traced_hand(trace_dir, name, gi):
    """Opening-hand card numbers from the pooled run's trace (`<job name>_gi<N>.json`)."""
    path = os.path.join(trace_dir, "%s_gi%d.json" % (name, gi))
    if not os.path.exists(path):
        return None
    g = json.load(open(path))
    return sorted(c["card"] for c in g.get("openingHand", []))


# ---- the CACHE ----------------------------------------------------------------------------
#
# Benching every reference on every question is not on: it is a full game replay per saved game, and
# the answer only changes when the ENGINE does. So the result is cached in a committed artifact
# (test/ref_bench.json) and each deck's entry is stamped with the engine state it was measured at.
#
# STAMPED PER DECK, not per file, and that is the whole point: it makes the refresh INCREMENTAL.
# `--stale-only` benches exactly the decks whose stamp no longer matches and leaves the rest alone,
# so the routine call costs nothing when nothing moved, and costs one deck when one deck's worth of
# play changed. A single global stamp would force the whole fleet through on any move.
#
# THE STAMP IS `git rev-parse HEAD:src` -- the source tree hash, not the commit, so a docs or script
# commit does not invalidate a measurement it cannot have affected. It still OVER-triggers (a comment
# under src/ moves it while play is identical), and the value-leaf driver answers that with a smoke
# play digest. Deliberately NOT copied here: that machinery exists because a value-leaf table costs
# 60-70 core-hours, where this whole bench is ~140 single games. Paying a re-bench you did not
# strictly need is cheaper than the apparatus for deciding you did not need it.
def src_fingerprint():
    try:
        return subprocess.run(["git", "rev-parse", "HEAD:src"], capture_output=True, text=True,
                              check=True).stdout.strip()
    except Exception:
        return ""


def load_cache(path):
    try:
        with open(path) as fh:
            return json.load(fh)
    except Exception:
        return {"decks": {}}


def write_json(path, results, args, live_keys=None):
    """MERGE this run's decks into the cache; never replace it.

    Replacing would make `--deck knights` silently delete every other deck's entry -- and the file
    still parses, so the viewer would simply report those decks as un-benched. Merging is what makes
    a per-deck refresh safe, which is what makes the cache usable at all.

    `live_keys` (every key that SOME reference folder maps to, computed before any --deck filter)
    drops the one kind of row a merge can never fix: an ORPHAN with no reference games behind it.
    It arises when a list is promoted -- its games move to `references/<Deck>/<v1-slug>/` and are
    benched there, against the archived list, under `<deck>_<v1_slug>`, while the plain `<deck>` row
    keeps the OLD list's verdict under the name of a new list that has no games yet. No bench can
    refresh it (nothing to run), so the viewer reads it as stale forever and carries the old list's
    tier forward. KittyEquipment v3 shipped with one (2026-10-22). Only rows with ZERO reference
    games go; every archived list's games stay in contention on their own list."""
    src = src_fingerprint()
    cache = load_cache(path)
    cache.setdefault("decks", {})
    if live_keys is not None:
        for k in sorted(set(cache["decks"]) - set(live_keys)):
            print("dropping orphan bench row '%s' (no reference folder maps to it)" % k)
            del cache["decks"][k]
    for r in results:
        short = [g["name"] for g in r["games"] if any(f.startswith("SHORTFALL") for f in g["flags"])]
        bad = [g["name"] for g in r["games"] if g["hand"].startswith("HAND")]
        cache["decks"][r["deck"]] = {
            "n": r["n"], "human": round(r["human"], 4), "search": round(r["search"], 4),
            "short": len(short), "shortfalls": short,
            # A game whose forced hand did not reconstruct was not a valid comparison, so a deck
            # carrying one is not "green" -- it is unmeasured, and silently counting it as a pass is
            # the same failure as an empty parse reading as clean.
            "hand_mismatch": len(bad), "hand_mismatch_games": bad,
            "src": src, "max_turns": args.max_turns,
            "policy": ("depth %d" % args.depth) if args.depth else "committed value_play",
        }
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w") as fh:
        json.dump(cache, fh, indent=1, sort_keys=True)
        fh.write("\n")


def superseded(path):
    """A references/suboptimal/<dir>/<file> with a PROPER references/<dir>/<file> for the same deck
    and shuffle: the proper game already bounds the engine at least as tightly, so the suboptimal copy
    is not benched (USER 2026-10-22). Same rule as test/viewer_protocol_check.py."""
    rel = os.path.relpath(path, os.path.join("references", "suboptimal"))
    return not rel.startswith("..") and os.path.exists(os.path.join("references", rel))


def require_beat(results, skipped):
    """--require-beat: every benched game must be STRICTLY beaten by the search -- an earlier win than
    the recorded line, or a win where it recorded none -- on a hand that reconstructed. This is the
    contract for references/suboptimal/ (USER 2026-10-22: "replayed as well with the expectation that
    we strictly beat them"). A game nothing could bench FAILS: a gate with no evidence must not pass."""
    bad = []
    for r in results:
        for g in r["games"]:
            s, h = g["search"], g["human"]
            beat = isinstance(s, int) and (h is None or s < h) and not g["hand"].startswith("HAND")
            if not beat:
                bad.append("%s/%s: human %s, search %s%s" % (r["deck"], g["name"], h, s,
                                                             " " + g["hand"] if g["hand"] else ""))
    bad += ["%s (%s): no deck to bench it on" % (slug, refdir) for slug, refdir, _ in skipped]
    n = sum(len(r["games"]) for r in results)
    if bad:
        print("\nREQUIRE-BEAT FAIL: %d of %d game(s) not strictly beaten by the search:" % (len(bad), n))
        for b in bad:
            print("  " + b)
        return 1
    print("\nREQUIRE-BEAT: all %d game(s) strictly beaten by the search" % n)
    return 0


def collect_deck(slug, refdir, deck, args):
    """Read a deck's references into rows. Runs NOTHING -- every deck is collected first so the
    whole fleet goes into ONE pooled batch (see run_pooled)."""
    games = []
    for path in sorted(glob.glob(os.path.join(refdir, "claude_s*_gi*.json"))):
        if args.suboptimal and superseded(path):
            print("superseded: %s has a proper reference for the same game, not benched" % path)
            continue
        r = json.load(open(path))
        games.append({"name": os.path.basename(path), "seed": r["seed"], "gi": r["game_index"],
                      "mull": r.get("mulligan") or {"count": 0, "bottom": []},
                      "opponent_land_model": bool(r.get("opponent_land_model")),
                      "opponent_shuffle_ordinal": bool(r.get("opponent_shuffle_ordinal")),
                      "human": r["win_turn"] if r.get("won") else None,
                      "want_hand": expected_hand(r)})
    for g in games:                       # a human win beyond the horizon is a loss on this scale
        if g["human"] is not None and g["human"] > args.max_turns:
            g["human"] = None
    return {"deck": slug, "games": games, "deck_obj": deck}


def report_deck(entry, wins, args, trace_dir):
    """Attach the pooled run's results to a deck's rows, flag them, and print the table."""
    slug, games, mt = entry["deck"], entry["games"], args.max_turns
    for g in games:
        name = job_name(slug, g)
        g["search"] = wins.get(name, "ERR")
        verdict = ""
        if trace_dir:
            want, got = g["want_hand"], traced_hand(trace_dir, name, g["gi"])
            if want is None:      verdict = "hand-unrecorded"
            elif got is None:     verdict = "HAND-NOLOG"
            elif want != got:     verdict = "HAND-MISMATCH"
        g["hand"] = verdict

    LOSS = mt + 1
    lp = lambda v: v if isinstance(v, int) else LOSS
    cell = lambda v: str(v) if isinstance(v, int) else (v if isinstance(v, str) else "NO-WIN")
    print("\n=== %s  (n=%d, max_turns=%d, no-win scores %d)" % (slug, len(games), mt, LOSS))
    print("%-26s %5s %4s | %6s %6s | %s" % ("reference", "seed", "gi", "human", "search", "flags"))
    for g in games:
        h, s = g["human"], g["search"]
        hi, si = (x if isinstance(x, int) else None for x in (h, s))
        flags = []
        if si is not None and hi is not None and si > hi: flags.append("SHORTFALL +%d" % (si - hi))
        if s is None and hi is not None:                  flags.append("SHORTFALL no-win (human %d)" % hi)
        if hi is not None and si is not None and si < hi: flags.append("search faster -%d" % (hi - si))
        if h is None and si is not None:                  flags.append("search wins (human no-win)")
        if g["hand"].startswith("HAND"):                  flags.append(g["hand"])
        g["flags"] = flags
        print("%-26s %5s %4s | %6s %6s | %s" % (
            g["name"], g["seed"], g["gi"], cell(h), cell(s), " ".join(flags)))
    n = len(games)
    print("%-26s %5s %4s | %6.3f %6.3f | avg (no-win = %d)" % (
        "AVG", "", "", sum(lp(g["human"]) for g in games) / n,
        sum(lp(g["search"]) for g in games) / n, LOSS))
    sys.stdout.flush()
    return {"deck": slug, "n": n, "games": games,
            "human": sum(lp(g["human"]) for g in games) / n,
            "search": sum(lp(g["search"]) for g in games) / n}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--deck", nargs="*", default=None, help="deck slugs (default: every reference deck)")
    ap.add_argument("--depth", type=int, default=None,
                    help="explicit lookahead depth (adds --ignore-play-profile); "
                         "default = omit, i.e. use the deck's committed value_play policy")
    ap.add_argument("--max-turns", type=int, default=deck_registry.MAX_TURNS)
    ap.add_argument("--threads", type=int, default=0,
                    help="pooled batch workers (0 = auto). Memory is now FLAT in this number: "
                         "one process loads the deck sidecars once, so a high width no longer "
                         "multiplies a 700 MB footprint per worker")
    ap.add_argument("--suboptimal", action="store_true",
                    help="bench references/suboptimal/<Deck>/ instead (known-slow aspirational targets)")
    ap.add_argument("--require-beat", action="store_true",
                    help="exit 1 unless the search STRICTLY beats every benched game (earlier win, or a "
                         "win where the recorded line has none) -- the references/suboptimal/ contract")
    ap.add_argument("--no-verify-hands", action="store_true",
                    help="skip the forced-hand check (drops the pooled run's --game-trace-dir)")
    ap.add_argument("--log-root", default=None,
                    help="keep the pooled run's per-game traces here instead of a temp dir")
    ap.add_argument("--json", default=None, metavar="PATH",
                    help="merge the per-deck summary into a cache file (e.g. test/ref_bench.json). "
                         "Each deck is stamped with `git rev-parse HEAD:src`; the play viewer reads "
                         "this to decide whether a deck's play is GREEN on its references")
    ap.add_argument("--stale-only", action="store_true",
                    help="with --json: bench only decks whose cached stamp differs from the current "
                         "src tree (and decks with no entry). This is the routine call -- it costs "
                         "nothing when the engine has not moved")
    args = ap.parse_args()
    if args.stale_only and not args.json:
        ap.error("--stale-only needs --json: without a cache there is nothing to compare against")

    decks = deck_registry.discover()
    root = "references/suboptimal" if args.suboptimal else "references"
    pairs = ref_dirs(root)
    # Every key a reference folder maps to, BEFORE the --deck filter: the orphan test is about the
    # whole tree, not this run. Not applied to --suboptimal, whose root names a different set.
    live_keys = None if args.suboptimal else {deck_registry.reference_deck_key(s) for s, _ in pairs}
    if args.deck:
        want = {deck_registry.slug(d) for d in args.deck}
        pairs = [p for p in pairs if p[0] in want]

    tmp = None
    trace_dir = args.log_root
    if not args.no_verify_hands and not trace_dir:
        tmp = tempfile.mkdtemp(prefix="ref_bench_", dir="logs")
        trace_dir = tmp
    if args.no_verify_hands:
        trace_dir = None

    entries, skipped, fresh = [], [], []
    cache_src = src_fingerprint()
    cached = load_cache(args.json)["decks"] if args.json else {}
    for slug, refdir in pairs:
        # The deck a reference folder was PLAYED on, which is not always the one that owns its slug
        # today (see ref_dirs -- an archived list keeps its references in its own subfolder).
        key = deck_registry.reference_deck_key(slug)
        if key not in decks:
            skipped.append((slug, refdir, key))
            continue
        if args.stale_only and cache_src and (cached.get(key) or {}).get("src") == cache_src:
            fresh.append(key)
            continue
        entry = collect_deck(key, refdir, decks[key], args)
        if entry["games"]:                # every game superseded -> nothing to bench for this deck
            entries.append(entry)

    # EVERY deck's games in ONE batch -- collect first, run once, then report. Reporting per deck as
    # it completes would re-introduce the barrier the pooling exists to remove.
    wins = run_pooled(entries, args, trace_dir)
    results = [report_deck(e, wins, args, trace_dir) for e in entries]
    if fresh:
        print("\n--stale-only: %d deck(s) already benched at this src tree, skipped: %s"
              % (len(fresh), " ".join(sorted(fresh))))

    print("\n=== SUMMARY (avg turn-to-win; lower is better; no-win scores %d)" % (args.max_turns + 1))
    print("%-18s %4s %8s %8s   %s" % ("deck", "n", "human", "search", "shortfalls"))
    tot_n = tot_short = 0
    for r in results:
        short = sum(1 for g in r["games"] if any(f.startswith("SHORTFALL") for f in g["flags"]))
        faster = sum(1 for g in r["games"] if any(f.startswith("search ") for f in g["flags"]))
        tot_n += r["n"]; tot_short += short
        print("%-18s %4d %8.3f %8.3f   %d/%d short, %d faster than human"
              % (r["deck"], r["n"], r["human"], r["search"], short, r["n"], faster))
    print("%-18s %4d %8s %8s   %d/%d short" % ("TOTAL", tot_n, "", "", tot_short, tot_n))
    for slug, refdir, key in skipped:
        via = "" if key == slug else " (bound to '%s' by deck_registry.REFERENCE_DECK)" % key
        print("SKIPPED %s (%s)%s: no decks/ folder with a decklist AND a profile for '%s' -- these "
              "references are NOT benched" % (slug, refdir, via, key))
    if args.json:
        write_json(args.json, results, args, live_keys)
        print("\nbench artifact -> %s" % args.json)
    if tmp:
        # --stale-only is the ROUTINE call and usually runs nothing, so it would otherwise leave an
        # empty logs/ref_bench_* directory behind on every invocation. Only mention (and keep) the
        # directory when something was actually written to it.
        try:
            if not os.listdir(tmp):
                os.rmdir(tmp)
                tmp = None
        except OSError:
            pass
    if tmp:
        print("\nper-game logs: %s" % tmp)
    if args.require_beat:
        sys.exit(require_beat(results, skipped))


if __name__ == "__main__":
    main()
