#!/usr/bin/env python3
"""Per-deck check for the horizon-honest no-win tie-break (DecisionProvider::GradesNoWinLeaf).

WHY THIS EXISTS. The tie-break ships DEFAULT ON, because a per-deck opt-in means every new deck
silently keeps a blindness we know how to fix until somebody remembers to look. But it is a
judgement about how to VALUE a position, and no single valuation suits every archetype, so each deck
needs a measurement. This automates it.

HOW TO READ THE RESULT -- and the mistake this script used to encode. THE METRIC IS THE BAR: this
lever exists for one reason, to lower avg turn-to-win, so a deck whose average it RAISES should opt
out. Do not go looking for a mechanism story first. In particular, do NOT try to rescue a regression
by escalating depth/budget: the tie-break only fires when a rollout reaches the horizon WITHOUT a
win, so raising depth/budget lets the search find real wins inside the horizon and the leaf stops
being consulted at all. A regression that "closes at 20x budget" has told you the lever stopped
FIRING, not that its valuation was sound -- the test is near-tautological for a leaf evaluator and
must not be used as grounds for keeping the default. (Escalation is still useful for EXPLAINING a
particular game once you have already decided from the metric.)

THE SAMPLE IS THE HARD PART. Binding rates are low and vary hugely by deck -- a deck that usually
wins well inside the horizon may change fewer than 1 game in 1,000, so a small run reports "0
changed" and that is indistinguishable from "the mechanism never fired". This script therefore
reports the CHANGED-GAME COUNT and refuses to call a sign it cannot support, printing the scale a
decisive run would need.

    python3 scripts/leaf_tiebreak_check.py decks/<Name>/<Name>.cod [--blocks 12] [--games 1000]

Several decks may be passed at once and they POOL INTO ONE batch (repo rule: one work queue, one
load-imbalance tail -- never a loop of per-deck invocations).

It runs BOTH arms in ONE pooled batch (per-job heurarm flags) at PRODUCTION search settings, splits
the seed blocks into two independent halves as a consistency check, and prints a verdict per deck.
It never edits code: adopting an opt-out is a one-line provider override you make deliberately.

See docs/design/horizon-honest-leaf.md and .claude/skills/analyze-deck.md step 5c2.
"""
import argparse
import collections
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SEED_SPACING = 100_000   # >> any sane games-per-cell, so seed ranges cannot overlap and replay games
SEED_BASE = 1_000_000
# THE BAR IS "OVERALL QUALITY AT PLAY SETTINGS" (USER, 2026-08-23) -- the depth/budget the deck's
# profile actually resolves to, NOT the suite's pinned d0/d3/d5 gate cells. Those are a gate, not the
# shipping configuration, and they differ: stompy ships d6 while the gate only ever probes d3/d5.
# A job that omits depth/budget resolves via value_play; the [play] line prints what it picked.
PLAY_CELL = (None, None)
GATE_CELLS = ((3, 10), (5, 20))   # opt-in cross-check; d0 has no search, so no tie-break to move
MIN_CHANGED = 20         # below this the net's sign is not worth reporting as a direction
MAX_TURNS = 8            # the runner's shipped default; unwon scores MAX_TURNS + 1


def build_manifest(decks, games, path, seeds, cells, force=False):
    """decks: list of (stem, deck_path, profile_path). All arms/decks pool into ONE batch."""
    jobs = []
    for stem, deck, profile in decks:
        for arm, on in (("base", False), ("leaf", True)):
            for depth, budget in cells:
                for seed in seeds:
                    # "~"-separated: deck stems contain both "-" and "_" (creature_giving), so
                    # splitting a job name on "_" silently drops decks from the table.
                    cell = "play" if depth is None else f"d{depth}"
                    j = {"name": f"{stem}~{arm}~{cell}~s{seed}", "deck": deck,
                         "profile": profile, "games": games, "seed": seed, "weight": 0,
                         "max_turns": MAX_TURNS}
                    if depth is not None:
                        # Pinning a depth needs the override: the profile may LOCK target_depth
                        # (value_play) and would otherwise reject an explicit depth.
                        j.update({"depth": depth, "budget_ms": budget, "ignore_play_profile": True})
                    jobs.append({**j,
                                 "flags": {"MTG_LEAF_GRADE_NOWIN": on,
                                           # --force: a deck that ALREADY opts out reads identical
                                           # in both arms (the provider gate is compiled in), so the
                                           # A/B would silently measure nothing. Off by default so
                                           # ordinary onboarding respects a deliberate opt-out.
                                           **({"MTG_LEAF_NOWIN_FORCE": on} if force else {})}})
    json.dump({"jobs": jobs}, open(path, "w"), indent=1)
    return sum(j["games"] for j in jobs)


def parse(out_path):
    # `.+?`, not `\S+`: a deck stem may contain SPACES ("Prevent Damage"), and `\S+` then matched
    # nothing at all -- every game silently dropped, reported as "0 changed of 0 paired" = NO SIGN.
    pat = re.compile(r"\[win\] job=(.+?) gi=(\d+) wt=(-?\d+)(?=\s|$)")
    res = collections.defaultdict(dict)
    with open(out_path, errors="replace") as stream:
        for line in stream:
            m = pat.search(line)
            if m:
                stem, arm, depth, seed = m.group(1).split("~")
                key, gi = (stem, arm, depth, seed), int(m.group(2))
                if gi in res[key]:
                    raise ValueError(f"duplicate game result: {m.group(1)} gi={gi}")
                res[key][gi] = int(m.group(3))
    return res


def validate_results(res, decks, seeds, games, cells):
    """Every manifest game must exist in both arms before any quality verdict."""
    if games <= 0 or not seeds:
        raise ValueError("empty sample; nothing was compared")
    expected = {(stem, arm, "play" if depth is None else f"d{depth}", f"s{seed}")
                for stem, _deck, _profile in decks
                for arm in ("base", "leaf") for depth, _budget in cells for seed in seeds}
    actual = set(res)
    if actual != expected:
        raise ValueError(f"missing or extra jobs: missing={sorted(expected - actual)}, "
                         f"extra={sorted(actual - expected)}")
    expected_games = set(range(games))
    for key, rows in res.items():
        if set(rows) != expected_games:
            raise ValueError(f"missing or extra games in {'~'.join(key)}: "
                             f"expected {games}, got {len(rows)}")
        if any(wt != -1 and not 1 <= wt <= MAX_TURNS for wt in rows.values()):
            raise ValueError(f"abandoned or invalid win turn in {'~'.join(key)}")


def compare(res, stem, seeds, cells):
    """-> (net turns, worse, better, games). Positive net = the tie-break is WORSE."""
    net = worse = better = games = 0
    for depth, _budget in cells:
        cell = "play" if depth is None else f"d{depth}"
        for seed in seeds:
            a = res.get((stem, "base", cell, f"s{seed}"))
            b = res.get((stem, "leaf", cell, f"s{seed}"))
            if not a or not b:
                continue
            games += len(a)
            for gi in a:
                # THE metric: loss-penalised win turn, unwon = max_turns+1 = 9.
                d = (MAX_TURNS + 1 if b[gi] < 0 else b[gi]) - (MAX_TURNS + 1 if a[gi] < 0 else a[gi])
                if d:
                    net += d
                    worse += d > 0
                    better += d < 0
    return net, worse, better, games


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("deck", nargs="+", help="one or more decks; they POOL into a single batch")
    ap.add_argument("--tag", default="check", help="output name under logs/leaf_tiebreak/")
    ap.add_argument("--blocks", type=int, default=12, help="seed blocks per cell (more = tighter sign)")
    ap.add_argument("--games", type=int, default=1000, help="games per cell")
    ap.add_argument("--quick", action="store_true", help="smoke the plumbing only (2 blocks x 200)")
    ap.add_argument("--seed-base", type=int, default=SEED_BASE,
                    help="start of the seed range; use a fresh base to EXTEND a sample "
                         "instead of re-running the seeds you already have")
    ap.add_argument("--gate-cells", action="store_true",
                    help="cross-check at the suite's pinned d3/d5 instead of the deck's PLAY settings")
    ap.add_argument("--force", action="store_true",
                    help="re-validate a deck that already opts out (forces the provider gate open)")
    ap.add_argument("--threads", type=int, default=0,
                    help="batch worker threads (0 = affinity-based default)")
    args = ap.parse_args()

    decks = []
    for d in args.deck:
        profile = os.path.splitext(d)[0] + ".profile.json"
        for p in (d, profile):
            if not os.path.exists(os.path.join(ROOT, p)):
                sys.exit(f"not found: {p}")
        decks.append((os.path.splitext(os.path.basename(d))[0], d, profile))

    blocks, games = (2, 200) if args.quick else (args.blocks, args.games)
    if blocks <= 0 or games <= 0:
        sys.exit("--blocks and --games must be positive")
    if games > SEED_SPACING:      # SEED-OVERLAP TRAP: jobs would replay each other's games
        sys.exit(f"--games must be <= {SEED_SPACING} (seed spacing) or seed ranges overlap and replay")
    seeds = [args.seed_base + i * SEED_SPACING for i in range(blocks)]

    from engine_bin import engine_bin, pgo_ensure
    pgo_ensure()
    binary = engine_bin("mtg")
    if not os.path.exists(binary):
        sys.exit("build/Release/mtg missing -- run ./build.sh first")
    outdir = os.path.join(ROOT, "logs/leaf_tiebreak")
    os.makedirs(outdir, exist_ok=True)
    manifest, out = f"{outdir}/{args.tag}.json", f"{outdir}/{args.tag}.out"

    cells = GATE_CELLS if args.gate_cells else (PLAY_CELL,)
    total = build_manifest(decks, games, manifest, seeds, cells, args.force)
    where = "the suite's pinned d3/d5 gate cells" if args.gate_cells else "each deck's PLAY settings"
    print(f"{total} games ({total // 2} paired) over {len(decks)} deck(s) at {where}, "
          "both arms in ONE pooled batch ...")
    env = dict(os.environ, MTG_DUMP_WINS="1")
    with open(out, "w") as fh:
        rc = subprocess.call([binary, "--batch", manifest, "--threads", str(args.threads)],
                             stdout=fh, stderr=subprocess.STDOUT,
                             cwd=ROOT, env=env)
    if rc != 0:
        sys.exit(f"batch failed (exit {rc}); see {out}")

    try:
        res = parse(out)
        validate_results(res, decks, seeds, games, cells)
    except ValueError as error:
        sys.exit(f"incomplete or invalid batch; no verdict: {error}")
    for stem, _deck, _prof in decks:
        report(res, stem, seeds, games, blocks, cells)


def report(res, stem, seeds, games, blocks, cells):
    # A comparison over ZERO paired games is a did-not-measure, never a verdict (the digest-test
    # no-power lesson): say so loudly instead of printing "NO SIGN".
    if compare(res, stem, seeds, cells)[3] == 0:
        print(f"\n=== {stem} ===\nERROR: 0 paired games parsed for this deck -- nothing was compared "
              "(job-name parse failure?). This is NOT a NO SIGN verdict.")
        return
    half = len(seeds) // 2 or 1
    splits = [("half A", seeds[:half]), ("half B", seeds[half:])]
    print(f"\n=== {stem} ===")
    print(f"{'split':10s} {'games':>8s} {'net turns':>10s} {'worse':>6s} {'better':>7s}"
          "   (negative = the tie-break HELPS)")
    signs = {}
    for label, split_seeds in splits:      # NOT `seeds`: shadowing it silently made ALL == one half
        net, w, b, n = compare(res, stem, split_seeds, cells)
        signs[label] = net
        print(f"{label:10s} {n:8d} {net:+10d} {w:6d} {b:7d}")
    net_all, w_all, b_all, n_all = compare(res, stem, seeds, cells)
    print(f"{'ALL':10s} {n_all:8d} {net_all:+10d} {w_all:6d} {b_all:7d}")

    changed = w_all + b_all
    rate = changed / n_all if n_all else 0.0
    print(f"\nbinding: {changed} changed games of {n_all} paired ({100 * rate:.3f}%)")

    if changed < MIN_CHANGED:
        # "0 changed" and "changed but neutral" are DIFFERENT results; never report them as one.
        print(f"\nVERDICT: NO SIGN AT THIS SAMPLE -- only {changed} game(s) changed, below the {MIN_CHANGED}"
              " needed\n  to trust a direction. This is NOT evidence the tie-break is harmless here;"
              " it may simply\n  not have fired enough to measure.")
        if changed:
            # `n_all` counts PAIRED observations, so one block contributes
            # `games` comparisons per cell. The two arms do not double that
            # denominator. Counting them here understated the rerun size 2x.
            need = int(MIN_CHANGED / rate / (len(cells) * games)) + 1
            print(f"  Re-run at roughly --blocks {max(need, blocks * 2)} to reach a decisive sample.")
        else:
            print(f"  Re-run at --blocks {blocks * 4} before concluding anything.")
        print("  If it stays unbindable at a large sample, the default (ON) is fine by default:"
              " a lever\n  that never fires costs the deck nothing.")
    elif net_all < 0:
        print("\nVERDICT: KEEP THE DEFAULT (ON). The tie-break lowers this deck's average.")
    elif net_all == 0:
        print("\nVERDICT: NEUTRAL. It fires but does not move the average; keep the default (ON).")
    else:
        consistent = all(v > 0 for v in signs.values())
        print("\nVERDICT: OPT OUT. The tie-break RAISES this deck's average"
              + (" on both halves." if consistent else " overall, though the halves disagree --"
                 " re-run at 2-4x --blocks to confirm before acting."))
        print("  THE METRIC IS THE BAR, and this lever's whole purpose is to lower it. Add")
        print(f"    bool GradesNoWinLeaf() const override {{ return false; }}")
        print("  to this deck's DecisionProvider, and record the measurement in")
        print("  docs/design/horizon-honest-leaf.md.")
        print("  Escalating depth/budget is NOT a rebuttal here -- it removes the very regime the")
        print("  leaf operates in, so it can only report that the lever stopped firing. Escalation")
        print("  belongs to the OTHER gate: 'are we preventing search from finding a win', tested")
        print("  game-by-game at UNLIMITED budget and the depth the game won at BEFORE the change.")
        print("  Run that too -- both gates block independently.")
        print("  The known cause, worth naming if it fits: opponent life at the horizon is a")
        print("  DAMAGE-RACE proxy, so a deck whose value is STORED rather than expressed as damage")
        print("  by the horizon (combo, storm, ramp) has its build-up priced at zero.")


if __name__ == "__main__":
    main()
