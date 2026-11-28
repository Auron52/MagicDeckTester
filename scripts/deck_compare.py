#!/usr/bin/env python3
"""Compare COMBINATIONS of one fixed card pool -- fast, paired, apparatus-symmetric.

    python3 scripts/deck_compare.py <spec.json> [--dry-run]     # the screen
    python3 scripts/deck_compare.py <spec.json> --preflight     # only the checks that need a human/AI
    python3 scripts/deck_compare.py <spec.json> --floor <tag[,tag]>   # bracket the bias floor
    python3 scripts/deck_compare.py <spec.json> --confirm <tag>       # re-measure on held-out seeds

The question this answers: given a base deck and a set of count changes, which combination is faster?
Card implementation and heuristic tuning are one-time costs per CARD; this is the per-COMBINATION
loop. Introducing a card the deck has never held is in scope -- the pre-flight (4) routes the
one-time part to a human or an AI and refuses until it is done.

Per-game cost varies by two orders of magnitude with the deck AND the apparatus (measured at d5 /
budget 20: slivers 9.8 ms/game with its keep table, 254.8 without it -- and an introduced card always
drops the table). Read the `ms=` on a 300-game probe before sizing a long run.

Design + all measurements behind it: docs/design/deck-combination-screening.md

Four things it does that a hand-rolled A/B does not:

1. INHERITED NUMBERING. The opening shuffle is a positional Fisher-Yates, so changing a count
   re-permutes the whole game and the two arms share nothing but the seed -- an unpaired measurement
   needing ~20x the games. Here every unchanged card keeps its number and a replacement INHERITS the
   number of the card it replaced, so both arms sort to one key order and differ only where the edit
   reaches. Measured on burn: 4,594 -> 215 games to resolve a 0.03t effect.
   `replace` is a PRIMITIVE, not remove+add: remove-then-add frees a number and inserts elsewhere,
   shifting everything between (measured 1.4x worse).

2. SHARED, SYMMETRIC APPARATUS. Every arm gets the SAME mulligan table, value model and play
   settings. Sharing is not a cheap approximation -- two different tables mulligan differently on
   hands unrelated to the edit, which injects divergence into the comparison (measured: sharing
   HALVES the standard error).

3. A COVERAGE PRE-FLIGHT ON BOTH CLIFFS, AND A POOL TABLE RATHER THAN A DROP. A hand the table
   cannot answer does not get a biased answer, it gets NO answer: `Decide` returns present=false and
   the caller falls through to the generic heuristic AND to lookahead bottoming, silently. Two ways
   in, and only the first used to be checked -- an UNBUCKETED CARD (any introduced card), and an
   UNTABLED COMPOSITION (compositions are enumerated capped at the BASE deck's bucket counts, so
   RAISING a small bucket makes hands reachable that were never tabled, on that arm alone: 6.32% for
   a 1-of raised to a 4-of, 0.0004% for a 4-of raised to a 5-of).
   Either way the driver generates a table for the POOL -- the union of every arm's cards at the
   highest count any arm plays them -- instead of dropping it. Coverage is then total BY
   CONSTRUCTION, and verify_coverage() + verify_bottoming() assert it before a game runs. Dropping
   was never free: ~0.063t of play quality on BOTH arms, ~22x per-game wall, and bottoming regressing
   to the lookahead (every shipped sidecar has bottoming_enabled). Small overflows below
   "max_fallback" (1%) just keep the shipped table -- regenerating for 0.0004% costs more than the
   bias it avoids. Dropping the TABLE would never drop the PLAY PROFILE either: that is
   MTG_EXHAUSTIVE_PROFILE=none on the batch, not a missing `profile` key.

4. AN INTRODUCED-CARD PRE-FLIGHT -- the part that needs a human or an AI, so it runs FIRST and
   REFUSES rather than measuring something else (`--preflight` runs just this). A card the screen has
   never seen before fails in three places, none of which announces itself:
     - not in cards.json      -> the engine throws "Unknown card template" inside a pooled batch,
                                 killing every arm's games with it. Route: .claude/skills/analyze-deck.md.
     - implemented with GAPS  -> the screen answers about a card the engine plays incompletely; the
                                 check is analyze_deck.py's own oracle-text scan, imported not copied.
     - absent from the profile's card_scores -> silent and ASYMMETRIC: ComputeHandScore SKIPS an
                                 unscored card (AIEngine.cpp), so hands holding it score lower, get
                                 mulliganed more, and the arm that plays the new card is marked down
                                 for playing it. The driver derives a POOL PROFILE for that case (one
                                 analyzer run over the union of every arm's cards, merged into the
                                 shipped profile) and gives the same one to every arm. Measured small
                                 and deck-shaped -- +0.0022 on slivers, and exactly 0 on a deck whose
                                 profile has a keep_model, which owns the keep and never reads
                                 card_scores. Cheap insurance (~20 s), not a rescue.

Spec format:

    {
      "base":          "decks/Slivers/Slivers.txt",
      "profile":       "decks/Slivers/Slivers.profile.json",   # optional: found beside base
      "value_profile": "decks/Slivers/Slivers.value.json",     # optional: found beside base
      "games": 20000, "seed": 910000, "depth": 5, "budget_ms": 20,
      "combinations": {
        "more_leeching": {"Hatchery Sliver": 2, "Leeching Sliver": 4},
        "cut_vial":      {"Aether Vial": 0, "Muscle Sliver": 6}
      }
    }

A combination is a map of card -> NEW COUNT (absent = unchanged, 0 = removed). A card not in the base
deck may be introduced by naming it, and the pre-flight above says what that costs.

ARM-VS-ARM PAIRING ("parent" / "centre", optional). Each arm is numbered against a REFERENCE arm and
inherits its numbers; the reference is base unless declared, so every arm pairs perfectly with base.
Two arms far from base that differ from EACH OTHER by one swap are NOT paired that way (their other
added cards land on different numbers), so to compare arms with each other declare the reference:

    "centre": "FINAL",                                   # every other arm is numbered against FINAL
    "parent": {"FINAL_hh": "FINAL", "DD": "base"},       # per-arm; overrides "centre"
    "replace": {"FINAL_hh": {"Rest for the Weary": "Heroes' Reunion"}}   # relative to the REFERENCE

A spec with neither key numbers exactly as before (byte-identical). The driver prints k (card copies
that differ) against n (card NUMBERS that differ) for every arm's declared pair and lists every other
misaligned pair -- see report_slot_alignment().

`profile` and `value_profile` default to the deck's siblings and are NOT optional in effect: with no
profile the engine loads MulliganProfile::DefaultProfile() and every arm plays a deck we do not ship
(on slivers that zeroes vial_target_mv and inflated a measured effect 2.6x). "allow_no_profile": true
is the deliberate hatch for a deck that genuinely has none yet.

`--floor <tag>` answers the question the screen cannot: is the measured delta bigger than the bias
the shared apparatus itself carries? It generates a throwaway low-R keep table for that ONE
combination and re-measures the same delta under it, so the bias is observed rather than predicted:

    bias = delta(under the own table[s]) - delta(under the shared table)

All four cells (2 decks x 2 tables) run in ONE pooled batch off the same game indices, so the
difference-of-differences is fully paired. When the arms hold different CARDS (an introduced card, or
one cut to 0) each deck gets its OWN table rather than both running under the variant's: one table
for both would leave the base deck's dropped card unbucketed on 40.0% of hands for a 4-of swap, which
is ~0.025t of one-sided damage against a bias of ~0.005t. The bias is then exactly the difference of
two WITHIN-deck nulls, both printed -- and a bracket only worries when the two nulls DIFFER.
Note what this does and does not bound: at a low R the own table carries its own sampling noise
(~0.01t at R=10, larger than the bias), so the bracket OVERSTATES the floor. That is the right
direction for a safety check and the wrong direction for an accuracy claim -- never treat the
own-table arm as "the accurate one".
"""
import argparse, gzip, hashlib, json, math, os, re, statistics as st, subprocess, sys
from pathlib import Path

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT  = os.path.join(ROOT, "logs", "deckcmp")
CARDS_JSON = os.path.join(ROOT, "src", "cards", "data", "cards.json")

# The card checks are analyze_deck.py's, imported rather than re-implemented: a screen must hold a
# newly introduced card to the SAME standard deck onboarding does, and two copies of an oracle-text
# scan would drift. analyze_deck.py does nothing at import (its work is behind Main()).
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from analyze_deck import LoadDeckCounts, LoadImplementedNames, CheckExistingCoverage  # noqa: E402
# The engine: PGO+LTO for screens (user, 2026-10-08: "It would also be good for screening changes."),
# built first by pgo_ensure() in main(); engine_bin() falls back to build/Release on a dirty src/.
# Byte-identical games either way, ~1.3x faster. MTG_PGO=0 pins Release.
from engine_bin import engine_bin, pgo_ensure, kind as engine_kind  # noqa: E402


def read_decklist(path, board="main"):
    """-> [(count, name)] in FILE ORDER. File order defines the base numbering, so it is load-bearing.

    Both formats, via analyze_deck's parser: 14 of the 17 decks in `decks/` are Cockatrice `.cod`
    XML, and a `.cod` fed to a split-on-space text parser does not fail loudly -- it yields nonsense
    card names. `LoadDeckCounts` returns an insertion-ordered dict, so file order survives.

    board="side" reads the sideboard, which a wish deck needs carried onto every arm."""
    return [(c, n) for n, c in LoadDeckCounts(Path(path), board=board).items()]


def decklist_body(ordered, side):
    """The text a decklist file holds: main zone, then the side zone under the header the loaders
    recognise. ONE helper because three call sites write decklists here and two of them silently
    omitted the sideboard -- see Spec.side for what that cost."""
    body = "\n".join(f"{c} {n}" for c, n in ordered) + "\n"
    if side:
        body += "Sideboard\n" + "\n".join(f"{c} {n}" for c, n in side) + "\n"
    return body


def base_numbering(deck):
    """Number the base 1..N in decklist order. Contiguity is not required by the engine (m_number is
    only ever equality-compared, never an index) -- it is just the obvious starting assignment."""
    m, nxt = {}, 1
    for count, name in deck:
        m[name] = list(range(nxt, nxt + count))
        nxt += count
    return m


def inherit_numbering(base_nums, base_counts, new_counts, pairs=None):
    """Unchanged copies keep their numbers; numbers freed by removed copies are INHERITED by added
    copies. Never renumber -- renumbering is the entire bug this exists to avoid.

    `pairs` is the spec's optional `replace` map for this arm ({removed card: added card}), and it
    makes the pairing EXACT where it used to be a convention: without it, freed numbers are handed
    out in sorted order, which is deterministic and fine for one added name but arbitrary as soon as
    two cards are added at once -- the slots are the same either way, but WHICH new card lands in the
    departing card's slots is then alphabetical rather than intentional. Anything the map does not
    cover falls back to the sorted rule."""
    freed_of, out = {}, {}
    for name, nums in base_nums.items():
        keep = min(new_counts.get(name, 0), base_counts[name])
        out[name] = nums[:keep]
        freed_of[name] = list(nums[keep:])
    high = max((max(v) for v in base_nums.values() if v), default=0)
    for src, dst in (pairs or {}).items():
        need = new_counts.get(dst, 0) - len(out.get(dst, []))
        take = freed_of.get(src, [])
        # Inherit from the END of the freed run. A card cut to k copies keeps its FIRST k numbers,
        # so the freed run is a SUFFIX -- and suffixes NEST: the arm keeping 1 Libation frees
        # {34,35}, the arm keeping 0 frees {33,34,35}. Taking from the end gives the replacement the
        # SAME numbers ({34,35}) in both, leaving 33 -- the number whose CARD actually differs -- as
        # the only difference. Taking from the front handed the replacement {33,34} in the 0-copy
        # arm, so a ONE-card difference moved TWO numbers and needlessly decorrelated the pair.
        #
        # The number SET stays {1..60} either way, which is the load-bearing invariant: ShuffleByKey
        # sorts by key(seed, m_number), so two arms with the same number set sort them into the SAME
        # order and position p holds the same number in both. Only the card AT a number can differ.
        # (Giving arms different number sets -- e.g. canonical per-card numbers out of a union pool
        # -- breaks that and measures far worse: 80.2% opening-hand alignment vs 95.8%. Tried and
        # rejected 2026-08-29.)
        for _ in range(min(need, len(take))):
            out.setdefault(dst, []).append(take.pop())
    freed = sorted(n for v in freed_of.values() for n in v)
    for name in sorted(new_counts):
        need = new_counts[name] - len(out.get(name, []))
        for _ in range(need):
            # A genuine size increase takes a fresh number; survivors keep their relative order either
            # way, so alignment degrades gracefully instead of collapsing.
            out.setdefault(name, []).append(freed.pop(0) if freed else (high := high + 1))
        out[name] = sorted(out.get(name, []))
    return {k: v for k, v in out.items() if v}


def table_candidates(path):
    """Every file that could supply a keep table for `path`, in the ENGINE's resolution order.

    `.gz` FIRST, because that is what `AttachExhaustiveSidecar` (MulliganProfileIO.h:858) does. This
    list used to be in the opposite order, so the driver could compute coverage from one file while
    the games ran on another. `decks/Slivers/` holds exactly that pair right now: a gitignored
    R=1 table sitting beside the committed R=60 `.gz`. Their buckets happen to be identical (so no
    measurement was affected) but their keep decisions are not -- identical bucketing was luck."""
    if not path:
        return []
    stem = re.sub(r"\.profile\.json$", "", path)
    return [path, path + ".gz",
            stem + ".keepmodel.exhaustive.profile.json.gz",
            stem + ".keepmodel.exhaustive.profile.json"]


def table_meta(path):
    """-> (resolved path, `exhaustive_keep` dict) for `path`, or (None, None) if it has no table.

    Refuses when two candidates exist and disagree about the BUCKETING: that is a silent
    apparatus swap, and the driver's coverage answer would be about a table the engine will not
    load."""
    found = []
    for p in table_candidates(path):
        if not os.path.exists(p):
            continue
        op = gzip.open if p.endswith(".gz") else open
        try:
            ek = (json.load(op(p, "rt")).get("exhaustive_keep") or {})
        except Exception:
            continue
        if ek.get("buckets"):
            found.append((p, ek))
    if not found:
        return None, None
    win, rest = found[0], found[1:]
    for p, ek in rest:
        if ek["buckets"] != win[1]["buckets"]:
            raise SystemExit(
                f"two keep tables beside {path} disagree about the bucketing -- refusing.\n"
                f"  the engine would load: {os.path.relpath(win[0], ROOT)} (K={len(win[1]['buckets'])})\n"
                f"  also present:          {os.path.relpath(p, ROOT)} (K={len(ek['buckets'])})\n"
                "  Coverage would be computed for one and the games played under the other. Move the\n"
                "  stale one aside (gitignored keep tables beside a deck have contaminated runs before).")
    return win


def table_buckets(path):
    """The exhaustive keep table's buckets (list of member-name lists), or None if there is none.
    Buckets are the unit of BOTH coverage tests below -- the policy is keyed on bucket composition,
    not on card names."""
    return (table_meta(path)[1] or {}).get("buckets")


def enum_cells(buckets, counts, hand=7):
    """Every size-`hand` composition `EnumComps` enumerates for `counts` under `buckets`."""
    n2b = {n: i for i, b in enumerate(buckets) for n in b}
    cap = [min(sum(c for n, c in counts.items() if n2b.get(n) == i), hand) for i in range(len(buckets))]
    out, cur = [], [0] * len(cap)

    def rec(i, rem):
        if i == len(cap):
            if rem == 0:
                out.append(tuple(cur))
            return
        for x in range(0, min(cap[i], rem) + 1):
            cur[i] = x
            rec(i + 1, rem - x)
        cur[i] = 0

    rec(0, hand)
    return out


def verify_table_for_deck(ek, counts, label, path):
    """The table's ENTRY COUNT is a fingerprint of the decklist it was generated for -- assert it.

    Every coverage answer in this driver rests on an assumption nothing checked: that `counts` are
    the counts the table was generated for. `fallback_rate` derives its caps from them, so if the
    decklist has been edited since the table was built, the caps are wrong and the driver reports
    full coverage for hands that will land as present=false. (The mirror of this mistake -- passing
    the ARM's counts as the generating counts -- was a real bug in `--floor`.) The sidecar records
    `commit` and `effective_R` but not the counts, so the check is structural: the number of size-7
    cells implied by the decklist must equal the number of entries. Verified exact on all 10
    committed tables, K=10..21, 7,758..431,144 entries."""
    want = enum_cells(ek["buckets"], counts)
    have = {tuple(e["comp"]) for e in (ek.get("entries") or [])}
    missing = [c for c in want if c not in have]
    if missing:
        ex = "; ".join(" ".join(f"{n}x{v}" for n, v in zip(("+".join(b) for b in ek["buckets"]), c) if v)
                       for c in missing[:2])
        raise SystemExit(
            f"{label} does not answer every hand this decklist can draw -- refusing.\n"
            f"  {os.path.relpath(path, ROOT)} has {len(have):,} cells; this decklist needs "
            f"{len(want):,}, of which {len(missing):,} are absent.\n"
            f"  e.g. {ex}\n"
            "  Those hands land as present=false: the generic heuristic keep AND lookahead bottoming,\n"
            "  silently. Regenerate the table for the current decklist (mulligan-profile.md), or\n"
            "  screen the decklist the table was built for.")
    # A SUPERSET is fine and is what a reweighted table looks like: it keeps the source deck's grid,
    # and cells the arm cannot draw get hypergeometric weight 0 (Comb(n,k)=0 for k>n) so they cannot
    # affect D_opt. Worth saying, because "10,945 entries for a 10,780-cell deck" reads like a bug.
    if len(have) > len(want):
        print(f"  ({label}: {len(have):,} cells for a {len(want):,}-cell decklist -- a superset, "
              "the extra cells carry weight 0)")


def table_cards(profile_path):
    """Card names the table has bucketed, or None if there is no table."""
    b = table_buckets(profile_path)
    return None if b is None else {n for bk in b for n in bk}


def comb(n, k):
    return math.comb(n, k) if 0 <= k <= n else 0


def pct(x):
    """Fixed 2dp hides exactly the distinction that matters here: raising a 4-of to a 5-of is
    0.0004% (harmless) and raising a 1-of to a 4-of is 6.32% (not), and both print as "0.00%" or
    "6.32%" under %.2f -- the first reading as a clean zero next to a warning block."""
    return f"{x*100:.2f}%" if x >= 0.0001 else f"{x*100:.4f}%"


def fallback_rate(buckets, base_counts, arm_counts, hand=7):
    """P(a size-`hand` opening hand resolves to a composition the table never enumerated).

    The SECOND coverage cliff, and the one nothing checked. `EnumComps` (analyzer/ExhaustiveKeep.cpp)
    caps each bucket at `min(count[b], H)` -- the BASE deck's count. So a combination that RAISES a
    bucket above its base size makes compositions reachable that were never tabled, and
    `ExhaustiveKeepPolicy::Decide` answers those with present=false: a silent fall-through to the
    generic heuristic, on the one arm whose counts changed. Cuts are always safe (they only make
    compositions unreachable), and a bucket already at >= `hand` copies cannot overflow at all.

    Exact, not sampled: sum the hypergeometric weight of every reachable composition that exceeds a
    cap. Enumeration is over compositions of 7 across K buckets -- milliseconds at any real K."""
    n2b = {n: i for i, b in enumerate(buckets) for n in b}
    K = len(buckets)
    cnt = lambda counts: [sum(c for n, c in counts.items() if n2b.get(n) == i) for i in range(K)]
    base, new = cnt(base_counts), cnt(arm_counts)
    cap = [min(c, hand) for c in base]
    # A bucket can only overflow if the cap was set by the BASE COUNT rather than by the hand size:
    # one already holding >= `hand` copies had every composition 0..hand enumerated, so raising it
    # further changes nothing a 7-card hand can express.
    over_idx = [i for i in range(K) if min(new[i], hand) > cap[i]]
    if not over_idx:
        return 0.0, []
    total, bad = comb(sum(new), hand), 0

    def rec(i, rem, cur, viol):
        nonlocal bad
        if i == K:
            if rem == 0 and viol:
                w = 1
                for b in range(K):
                    w *= comb(new[b], cur[b])
                bad += w
            return
        for x in range(0, min(new[i], rem) + 1):
            cur[i] = x
            rec(i + 1, rem - x, cur, viol or x > cap[i])
        cur[i] = 0

    rec(0, hand, [0] * K, False)
    over = [f"[{i}] {', '.join(buckets[i])} {base[i]}->{new[i]}" for i in over_idx]
    return (bad / total if total else 0.0), over


def score(path, arms, max_turns, expect=None):
    """Per-arm {game_index: win_turn}. Unwon prints wt=-1 and is scored max_turns+1 -- the repo's
    primary objective. A regex that only accepts \\d+ silently DROPS those games and biases the mean.

    `expect` is the per-job game count, and a short job is a REFUSAL. Everything downstream pairs on
    the intersection of game indices, so a job that died halfway just makes `n` smaller and prints a
    perfectly ordinary-looking number -- the "a truncated run reads as a result" failure CLAUDE.md
    exists to prevent. The raw log is left intact for diagnosis.

    NOT ANCHORED, and finditer rather than search. Many workers share one stderr with the batch
    monitor thread, so a record can legitimately land part-way through a line if some other writer
    left its line unterminated (the `[batch] heartbeat` beat did exactly that until BatchRunner.cpp
    was made to build its line and write it once). An anchored `re.match` dropped such a record and
    turned a COMPLETE 2.04M-game screen into "39,999 of 40,000 -- refusing to report a number",
    throwing away 70 minutes of 32-core work over a lost newline. The record is present and correct
    wherever it sits on the line, so parse it; the completeness gate above is what still catches a
    genuinely truncated run, and it keeps its full force because it counts DISTINCT game indices."""
    got = {a: {} for a in arms}
    for line in open(path):
        for m in re.finditer(r"\[win\] job=(\S+) gi=(\d+) wt=(-?\d+)", line):
            if m.group(1) in got:
                wt = int(m.group(3))
                got[m.group(1)][int(m.group(2))] = max_turns + 1 if wt < 0 else wt
    # `expect` may be an int (every job runs the same count, the normal case) or a {job: count} map,
    # which is what the index-carry phase needs: a carrying arm deliberately runs FEWER games, so a
    # flat expectation would make the completeness gate fire on exactly the feature that works. The
    # per-job form keeps the gate at full strength -- it still demands an EXACT count, just the
    # count the driver asked the engine for.
    want = (lambda a: expect.get(a)) if isinstance(expect, dict) else (lambda a: expect)
    short = {a: len(g) for a, g in got.items() if want(a) is not None and len(g) != want(a)}
    if short:
        raise SystemExit(
            "the batch did not finish every game -- refusing to report a number.\n"
            + "".join(f"  {a:24s} {n:,} of {want(a):,}\n" for a, n in sorted(short.items()))
            + f"  The log is intact: {os.path.relpath(path, ROOT)}")
    return got


def run_batch(jobs, outdir, name, threads, env=None, pin_deck=None):
    """One pooled `mtg --batch` over every job. -> path of the stderr log the wins were dumped to.

    `pin_deck` (the spec's BASE decklist) sets MTG_PROVIDER_DECK on the whole batch: every arm is a
    DECLARED modification of that deck, so its provider is the base deck's by construction, never
    re-detected from an edited list that may have lost or gained a signature card (user directive
    2026-08-13 -- no room for a silent misroute in the modification context). Detection still runs
    per job for REPORTING: a `provider_detected=` on the [play] line becomes the crossing NOTE below.

    The batch's own progress lines are TEED to stdout instead of being left in the log. `[batch]
    heartbeat: N/M workers busy` is the first-ten-minutes check CLAUDE.md mandates and `SLOW-GAME` is
    how a pathological game announces itself -- and both were landing in a file that also carries one
    `[win]` line per game, so on the last floor run the single heartbeat was line 80,006 of 80,006.
    A screen can run for hours; it should not be silent for them."""
    man = os.path.join(outdir, f"{name}.manifest.json")
    json.dump({"jobs": jobs}, open(man, "w"), indent=1)
    err = os.path.join(outdir, f"{name}.err")
    benv = {**os.environ, "MTG_DUMP_WINS": "1", **(env or {})}
    if pin_deck:
        benv["MTG_PROVIDER_DECK"] = os.path.abspath(pin_deck)
    with open(err, "w") as e, open(os.path.join(outdir, f"{name}.out"), "w") as o:
        p = subprocess.Popen([engine_bin("mtg"), "--batch", man,
                              "--threads", str(threads or os.cpu_count())],
                             stdout=o, stderr=subprocess.PIPE, text=True, cwd=ROOT,
                             env=benv)
        for line in p.stderr:
            e.write(line)
            if line.startswith("[batch]") or line.startswith("[play]") or "SLOW-GAME" in line:
                print("  | " + line.rstrip(), flush=True)
        rc = p.wait()
    if rc != 0:
        raise SystemExit(f"batch failed rc={rc}; see {err}")
    bad = provider_split(err)
    if bad:
        raise SystemExit(
            "arms ran under DIFFERENT archetype providers -- REFUSING the comparison.\n  "
            + "\n  ".join(f"{p_}: {', '.join(sorted(t))}" for p_, t in sorted(bad.items()))
            + "\n\n  Every arm of a spec is a DECLARED modification of the base deck, so every job is pinned"
              "\n  to the base deck's provider (MTG_PROVIDER_DECK on the batch). A split under that pin"
              "\n  means the pin did not reach the engine -- a driver/engine BUG, not a property of the"
              "\n  edit. Nothing above is a number to read.")
    for arm, (eff, det) in sorted(provider_crossings(err).items()):
        print(f"  NOTE: '{arm}' crosses the archetype signature -- detection on its edited list says"
              f" {det};\n        it runs under {eff}, inherited from the base deck (identity is the"
              f" spec's, by construction).\n        Hooks keyed on a card this edit removed are inert;"
              f" a card only ANOTHER archetype has\n        heuristics for is played generically."
              f" If this edit is meant as a NEW deck rather than a\n        modification, screening is"
              f" the wrong instrument -- analyse it via analyze-deck.md instead.", flush=True)
    return err


def provider_split(err_path):
    """-> {provider: {arm, ...}} if the arms disagree, else {}. Read off the batch's own `[play]` line.

    Reported by the engine rather than re-derived here: detection reads card params, and a Python
    mirror of it would be a second implementation free to drift from the one that decides play."""
    seen = {}
    try:
        for line in open(err_path):
            if not line.startswith("[play] "):
                continue
            parts = line.split()
            name = parts[1]
            prov = next((x.split("=", 1)[1] for x in parts if x.startswith("provider=")), None)
            if prov:
                seen.setdefault(prov, set()).add(name.split("__")[0])
    except OSError:
        return {}
    return seen if len(seen) > 1 else {}


def provider_crossings(err_path):
    """-> {arm: (effective, detected)} for arms whose edited list DETECTS a different provider than
    the one they ran under (the pin). Read off the engine's own `provider_detected=` report -- the
    crossing is surfaced, never routed on."""
    out = {}
    try:
        for line in open(err_path):
            if not line.startswith("[play] ") or " provider_detected=" not in line:
                continue
            parts = line.split()
            arm = parts[1].split("__")[0]
            eff = next(x.split("=", 1)[1] for x in parts if x.startswith("provider="))
            det = next(x.split("=", 1)[1] for x in parts if x.startswith("provider_detected="))
            out[arm] = (eff, det)
    except OSError:
        return {}
    return out


def job_costs(err_path):
    """{job: ms per game} from the batch's own per-job summary. -> {} if it cannot be read.

    Printing this per arm replaces the advice it makes obsolete: the skill used to say "read the ms=
    on a 300-game probe before sizing a long run", and a 300-game probe is dominated by fixed startup
    -- the same burn job measured 42.5 and 114 ms/game on two 300-game runs against 59.3 at 20,000.
    The number that matters is the one THIS run produced, and per ARM, because arms are not equally
    expensive: slivers' base arm cost 1,632,530 ms against cut_vial's 280,522 for the same 20,000
    games (5.8x -- Aether Vial's enumeration), so a screen's wall clock is set by its priciest arm."""
    out = re.sub(r"\.err$", ".out", err_path)
    costs = {}
    try:
        for line in open(out):
            m = re.match(r"(\S+): played=(\d+) .*ms=(\d+)", line)
            if m and int(m.group(2)):
                costs[m.group(1)] = int(m.group(3)) / int(m.group(2))
    except OSError:
        pass
    return costs


# ============================================================================================
# INDEX CARRY -- skip the games an arm cannot possibly play differently.
#
# USER's idea (2026-10-13): *"keep track of the cards that are relevant (drawn, available) in each
# game ... skip games where we have no access to changed cards."*
#
# THE ARGUMENT, because everything below is only as good as it. The engine records, per game, which
# maindeck card INDICES the game could have seen (src/core/IndexCarry.h; `MTG_INDEX_CARRY=1` emits
# `[icarry] job= gi= acc= wlr= tutor=`). Two arms share a numbering, and ShuffleByKey sorts by
# key(seed, m_number), so position p holds the same NUMBER in both arms -- only the CARD at a number
# can differ. If the base game never accessed any number whose card this arm changed, then by
# induction on decisions the arm's game is in an identical state at every decision it makes: same
# inputs, same choice, same next state. The first divergence would have to be an access to a changed
# number, and there is none. So the arm's result EQUALS base's, and its mask equals base's too --
# which is why base's mask may be used to decide the arm's skips.
#
# ...PROVIDED NOTHING READS THE LIBRARY WITHOUT RECORDING IT. Library iteration IS recorded (as a
# conservative whole-library read), but five call sites deliberately read it through the
# non-recording Library::RawAt, and the induction above is false for any of them whose value can
# differ between the arms. They are NOT interchangeable:
#
#   * Dominance.h's fold and TurnSolver's BuildSimKey digests are SAFE BY CONSTRUCTION. They are
#     equality/memo keys: an undrawn swap perturbs every key on both sides identically, so the
#     equality RELATION -- all a memo consumes -- is preserved.
#   * GoldFishRunner's two setup walks are SETUP-ONLY (pre-shuffle, decklist order; they assign the
#     very numbers the mask is keyed on).
#   * KeepModel's Lib* loop and TurnSolver's sac-for-mana pip walk read decision VALUES. Those are
#     the two preconditions this module checks, and they are checked HERE because the driver is what
#     owns the decklists and the model.
#
# So the precondition list below must stay in 1:1 correspondence with the RawAt call sites. That is
# not left to memory: carry_sites_unchanged() greps the tree and REFUSES to carry if the set moved.
# ============================================================================================

# Every non-recording library read, as (file, how many). Keep in sync with Library::RawAt's callers.
CARRY_RAWAT_SITES = {
    "src/ai/Dominance.h":            1,   # memo fold                      -- safe by construction
    "src/ai/TurnSolver.cpp":         3,   # pip walk + 2 BuildSimKey digests -- 1 needs a precondition
    "src/ai/KeepModel.cpp":          1,   # Lib* features                  -- needs a precondition
    "src/runner/GoldFishRunner.cpp": 2,   # numbering stamp + validation   -- setup-only
}

# MidGameFeature names that read library COMPOSITION (KeepModel.h v6 + the v9 interaction). A model
# that splits on any of these turns an UNDRAWN card into a decision input, which is exactly the
# "inaccessible != irrelevant" trap -- the carry is then invalid for any swap that moves the
# corresponding count. `library_size` is deliberately NOT here: it is swap-invariant at a fixed deck
# size, and a spec that changes the deck size is already flagged as a probable typo.
CARRY_LIB_FEATURES = {"lib_lands", "lib_creatures", "lib_damage_sources", "lib_draw_engines",
                      "lib_land_density_pct", "plan_dig_yield"}


def carry_sites_unchanged():
    """-> (ok, message). Refuses the carry if a new non-recording library read has appeared.

    This is the guard that matters most over time: every argument above is about a KNOWN set of
    unrecorded reads, and a sixth one added later would silently make the skip unsound while every
    visible check still passed. Counting is crude on purpose -- it cannot tell a safe new site from
    an unsafe one, so it refuses either way and makes someone write the argument down."""
    found, missing = {}, []
    for rel in sorted(CARRY_RAWAT_SITES):
        p = os.path.join(ROOT, rel)
        if not os.path.exists(p):
            missing.append(rel)
            continue
        found[rel] = len(re.findall(r"\.RawAt\(", open(p).read()))
    if missing:
        return False, "index-carry: these files no longer exist: " + ", ".join(missing)
    drift = {k: (CARRY_RAWAT_SITES[k], v) for k, v in found.items() if v != CARRY_RAWAT_SITES[k]}
    # A site in a file the registry does not list at all is the same hazard, so sweep the tree too.
    extra = []
    for dirpath, _dirs, files in os.walk(os.path.join(ROOT, "src")):
        for f in files:
            if not f.endswith((".cpp", ".h")):
                continue
            rel = os.path.relpath(os.path.join(dirpath, f), ROOT)
            if rel == "src/core/Library.h" or rel in CARRY_RAWAT_SITES:
                continue
            if re.search(r"\.RawAt\(", open(os.path.join(dirpath, f)).read()):
                extra.append(rel)
    if drift or extra:
        parts = ["index-carry REFUSED: the set of non-recording library reads (Library::RawAt) moved,"
                 " so the skip's soundness argument no longer covers the tree."]
        for k, (want, got) in sorted(drift.items()):
            parts.append(f"    {k}: registry says {want} site(s), found {got}")
        for k in sorted(extra):
            parts.append(f"    {k}: NEW file with a RawAt call, not in the registry")
        parts.append("  Write the argument for each new site (safe by construction? or a consumer-side"
                     " precondition?),")
        parts.append("  then update CARRY_RAWAT_SITES. Do NOT just bump the count.")
        return False, "\n".join(parts)
    return True, ""


def model_split_features(value_profile):
    """-> set of feature names the value model's trees split on, or None if there is no model.

    The serialized tree is a flat node list; an INTERNAL node is [feature, threshold, lo, hi] and a
    LEAF is [value]. Reading the model rather than trusting a doc is the point: the precondition is
    about what this deck's model actually consults."""
    if not value_profile or not os.path.exists(value_profile):
        return None
    em = (json.load(open(value_profile)) or {}).get("eval_model")
    if not em:
        return None
    feats = set()
    for tree in em.get("trees") or []:
        for node in tree:
            if isinstance(node, list) and len(node) == 4 and isinstance(node[0], str):
                feats.add(node[0])
    for k in (em.get("coefs") or {}):
        feats.add(k)
    return feats


def nonland_pip_vector(counts, db):
    """Per-colour coloured pips summed over NONLAND cards, deck-wide. -> (W,U,B,R,G).

    This is exactly what TurnSolver's ChosenFloatColorCandidates accumulates (its `scan` returns
    early for lands and sums hand + LIBRARY + graveyard + battlefield). Deck-wide equality is what
    the carry needs, and it is SUFFICIENT rather than merely necessary: a skipped game never draws
    the changed slots, so those cards sit in the library for the whole game and are counted in every
    one of that walk's zones throughout -- the totals therefore cannot drift apart mid-game.
    MAGNITUDE, not just presence: the walk `stable_sort`s the colours by DESCENDING demand, so two
    decks with the same nonzero colours but different totals can order the float-colour fan
    differently, and enumeration order is not something to be casual about under a budget."""
    pips = [0, 0, 0, 0, 0]
    for name, n in counts.items():
        c = db.get(name)
        if not c or "Land" in (c.get("types") or []):
            continue
        cost = c.get("mana_cost") or ""
        for i, sym in enumerate("WUBRG"):
            # {B/G} hybrids and {2/W} count toward each listed colour, the same way ManaCost parses
            # them -- over-counting a hybrid is the conservative direction for an EQUALITY test.
            pips[i] += n * len(re.findall(r"\{[^}]*" + sym + r"[^}]*\}", cost))
    return tuple(pips)


def changed_numbers(base_nums, arm_nums):
    """Card NUMBERS whose card differs between base and this arm. -> set of ints.

    Both arms draw the same NUMBER at the same shuffle position (inherit_numbering's load-bearing
    invariant: the number SET stays {1..60}, and ShuffleByKey sorts by key(seed, number)), so a
    number is the unit the mask speaks in and the only thing that can differ is the card AT it."""
    owner = {}
    for name, nums in base_nums.items():
        for n in nums:
            owner[n] = name
    out = set()
    for name, nums in arm_nums.items():
        for n in nums:
            if owner.get(n) != name:
                out.add(n)
    # A number base used and this arm does not (a genuine size decrease) also counts as changed.
    for n, name in owner.items():
        if all(n not in nums for nums in arm_nums.values()):
            out.add(n)
    return out


def copy_distance(a, b):
    """Card COPIES that differ between two count maps -- the fewest card numbers that can differ
    between their numberings (k swaps move k numbers; a size change moves the larger side)."""
    names = set(a) | set(b)
    return max(sum(max(a.get(n, 0) - b.get(n, 0), 0) for n in names),
               sum(max(b.get(n, 0) - a.get(n, 0), 0) for n in names))


def report_slot_alignment(spec, show_max=30):
    """Print, per pair of arms, the card copies that differ (k) against the card NUMBERS that differ
    (n). n == k means the pair is SLOT-ALIGNED: every number either holds the same card in both arms
    or holds one of the k copies that genuinely differ, so the two arms are dealt the same cards
    everywhere else. n > k means unchanged cards sit on different numbers and the pair is dealt
    different cards for no reason -- unbiased, but noisier (round 15 of the SelesnyaLifegain screen:
    hh vs rr k=2, n=6, se 4-8x the slot-paired rerun's).

    Every arm's DECLARED pair (arm vs its reference: base unless "parent"/"centre" names another)
    is aligned by construction, so a WARNING there is a driver bug. Undeclared pairs are listed only
    when misaligned, with the declaration that would fix them. -> number of declared-pair warnings."""
    tags = list(spec.arms)
    nums = {t: spec.numbering(t) for t in tags}
    kn = lambda a, b: (copy_distance(spec.arms[a], spec.arms[b]), len(changed_numbers(nums[a], nums[b])))
    print("\nslot alignment (k = card copies that differ, n = card NUMBERS that differ; paired when n == k):")
    warn, declared = 0, set()
    for t in tags[1:]:
        ref = spec.parent[t]
        declared.add(frozenset((t, ref)))
        k, n = kn(t, ref)
        line = f"  {t:>22s} vs {ref:<22s} k={k:<3d} n={n:<3d} "
        if n == k:
            line += "paired"
        else:
            warn += 1
            line += f"WARNING: declared pair NOT slot-aligned (+{n - k})"
        if ref != "base":
            kb, nb = kn(t, "base")
            # Not a warning: the arm was numbered against its reference, and base alignment is what
            # that can cost when the arm puts back a card its reference cut. Shown so it is a choice.
            line += f"   [vs base k={kb} n={nb}" + (f", +{nb - kb} paid for the reference]" if nb > kb else "]")
        print(line)
    bad, total, aligned = [], 0, 0
    for i, a in enumerate(tags):
        for b in tags[i + 1:]:
            # Every arm's pairing with base is already on its line above (declared, or in brackets).
            if frozenset((a, b)) in declared or "base" in (a, b):
                continue
            total += 1
            k, n = kn(a, b)
            if n == k:
                aligned += 1
            else:
                bad.append((k, n - k, a, b))
    if total:
        print(f"  other pairs: {aligned} of {total} slot-aligned"
              + ("" if not bad else f"; {len(bad)} NOT (closest first):"))
    for k, e, a, b in sorted(bad)[:show_max]:
        print(f"  {a:>22s} vs {b:<22s} k={k:<3d} n={k + e:<3d} unpaired (+{e})")
    if len(bad) > show_max:
        print(f"  ... and {len(bad) - show_max} more")
    if bad:
        k, e, a, b = sorted(bad)[0]
        print(f"  To compare two arms against EACH OTHER, declare one as the other's reference --\n"
              f"  e.g. \"parent\": {{\"{b}\": \"{a}\"}}, or \"centre\": \"<tag>\" for a census round --\n"
              f"  so they differ only in the copies that differ. The base-relative estimate is unbiased\n"
              f"  either way; an unpaired arm-vs-arm difference is just noisier.")
    return warn


def carry_mask_bits(numbers):
    """Card numbers -> the uint64 the engine builds (BitForNumber: bit = number - 1).

    A number outside 1..64 cannot be represented, and the engine degrades such a read to MarkAll
    rather than aliasing it onto another card's bit -- so a maindeck over 64 cards simply never
    skips. Mirror that here by refusing instead of silently dropping the out-of-range bits."""
    bad = sorted(n for n in numbers if not 1 <= n <= 64)
    if bad:
        return None, (f"index-carry: card number(s) {bad} are outside the 64-bit mask; the recorder "
                      f"marks every card accessible in that case, so nothing would skip anyway")
    m = 0
    for n in numbers:
        m |= 1 << (n - 1)
    return m, ""


def carry_eligibility(spec, tag, base_nums, arm_nums, db, model_feats):
    """Can this arm's games be skipped on the mask? -> (changed_mask, [reasons it cannot]).

    Every reason is reported even when the first already disqualifies the arm: the useful output of
    a refusal is WHY, and "it would also have failed the pip test" changes what you try next."""
    reasons = []
    changed = changed_numbers(base_nums, arm_nums)
    if not changed:
        reasons.append("no card differs from base (nothing to skip ON -- this arm IS base)")
    mask, err = carry_mask_bits(changed)
    if err:
        reasons.append(err)
        mask = None
    # (1) the value model must not read library COMPOSITION.
    if model_feats:
        bad = sorted(model_feats & CARRY_LIB_FEATURES)
        if bad:
            reasons.append(f"the value model splits on library-composition feature(s) {', '.join(bad)}"
                           f" -- an UNDRAWN card is a decision input, so the mask does not bound it")
    # (2) the sac-for-mana float-colour walk reads a deck-wide nonland pip AGGREGATE.
    vb = nonland_pip_vector(spec.counts, db)
    va = nonland_pip_vector(spec.arms[tag], db)
    if vb != va:
        moved = ", ".join(f"{c} {b}->{a}" for c, b, a in zip("WUBRG", vb, va) if b != a)
        reasons.append(f"the nonland coloured-pip total moves ({moved}) -- ChosenFloatColorCandidates"
                       f" sums it over the LIBRARY, so an undrawn swap changes the float-colour fan")
    return mask, reasons


def carry_masks(err_path, want_jobs):
    """Parse `[icarry] job= gi= acc= wlr= tutor=` -> {job: {gi: (acc, wlr, tutor)}}."""
    out = {j: {} for j in want_jobs}
    try:
        for line in open(err_path):
            for m in re.finditer(r"\[icarry\] job=(\S+) gi=(\d+) acc=([0-9a-f]+) wlr=(\d+) tutor=(\d)",
                                 line):
                if m.group(1) in out:
                    out[m.group(1)][int(m.group(2))] = (int(m.group(3), 16), int(m.group(4)),
                                                        int(m.group(5)))
    except OSError:
        pass
    return out


def carry_skip_set(masks, changed_mask, verify_every):
    """Which game indices this arm may skip. -> (skip set, sample set, stats).

    THREE things force a game to play, and each is a different hazard:
      * `(acc & changed) != 0`      -- it could reach a changed card. The whole test.
      * `tutor`                     -- a tutor can name a SIDEBOARD card, which the 60-bit maindeck
                                       mask does not cover at all, so accessibility says nothing.
      * `wlr > 0`                   -- something did a whole-library read; `acc` is then all-ones and
                                       the first test already refuses, but it is asserted separately
                                       so a future recorder bug cannot turn into a silent skip.
    `verify_every`: hold back every Nth otherwise-skippable game and PLAY it anyway, so the claim
    "this game is identical to base" is checked against the engine on real games rather than argued.
    Not optional and not sampled randomly -- a deterministic stride keeps the verification set
    reproducible from the spec alone."""
    skip, sample = set(), set()
    forced = {"access": 0, "tutor": 0, "wlr": 0}
    # Count the SKIPPABLE games seen, not len(skip). Using len(skip) was a real bug and an
    # instructive one: it never advances while the branch keeps choosing `sample`, so `0 % N == 0`
    # stayed true and EVERY skippable game went into the verification set -- 88 of 88, a run that
    # reported "0.0% skipped" and still passed every check, because verifying everything is sound,
    # just worthless. A performance feature that silently performs nothing is the failure mode to
    # design against here.
    seen = 0
    for gi, (acc, wlr, tutor) in sorted(masks.items()):
        if tutor:
            forced["tutor"] += 1
            continue
        if wlr:
            forced["wlr"] += 1
            continue
        if acc & changed_mask:
            forced["access"] += 1
            continue
        seen += 1
        if verify_every > 0 and seen % verify_every == 1:
            sample.add(gi)
        else:
            skip.add(gi)
    return skip, sample, forced


def run_with_carry(spec, jobs, env, label, decks, profile):
    """Run the pooled batch, skipping the games the index carry proves cannot differ from base.

    -> (got, carry_report) with `got` in exactly the shape score() returns, so every caller
    downstream is unchanged: a skipped game is FILLED IN from base, which is not a fabrication but
    the literal content of the proof ("this game plays identically").

    TWO WAVES, AND THAT NEEDS SAYING OUT LOUD because CLAUDE.md forbids waves in a pooled run. The
    rule's own carve-out is "a barrier is only allowed where a genuine data dependency requires it",
    and this is that case: which games an arm may skip is a FUNCTION of base's masks, so base must
    finish first. The damage is bounded and known -- wave 1 is base alone (1 cell per format, ~14% of
    a 7-arm spec), wave 2 is everything else and keeps the single tail the rule is really about. It
    is NOT the forbidden shape (one batch per arm, or per deck, or per phase of equal size).

    WHY BASE'S MASK MAY DECIDE AN ARM'S SKIPS -- the induction, once more, because it is the whole
    feature: two arms share a numbering and ShuffleByKey sorts by key(seed, number), so position p
    holds the same number in both. If base never accessed a changed number, then at every decision
    the arm sees identical inputs, so it chooses identically and reaches an identical state; the
    first divergence would require accessing a changed number, and there is none. Hence the arm's
    result AND its mask equal base's."""
    # Driver-only bookkeeping rides on the job dicts under a DOUBLE underscore and is stripped before
    # the manifest is written. Single-underscore keys are left alone on purpose: `_no_profile_
    # deliberate` is an inert key that is MEANT to reach the manifest, as a record that the
    # no-profile hatch was taken deliberately rather than by accident.
    strip = lambda j: {k: v for k, v in j.items() if not k.startswith("__")}
    carry_report = {"eligible": {}, "refused": {}, "skipped": {}, "forced": {}, "verified": {}}
    base_jobs = [j for j in jobs if j.get("__tag") == "base"]
    other_names = {j["name"] for j in base_jobs}
    other_jobs = [j for j in jobs if j["name"] not in other_names]
    if not base_jobs:
        raise SystemExit("index_carry: this run has no `base` cell, so there is no mask to carry "
                         "from (a --confirm of a single arm cannot carry)")

    # ---- WAVE 1: base only, with the recorder armed. -------------------------------------------
    print(f"\nindex-carry wave 1/2: base only ({len(base_jobs)} cell(s)), recording accessibility")
    err1 = run_batch([strip(j) for j in base_jobs], spec.out,
                     f"{spec.stem}.{label}.carrybase", spec.threads,
                     dict(env, MTG_INDEX_CARRY="1"), pin_deck=spec.base_path)
    got = score(err1, [j["name"] for j in base_jobs], spec.maxturn, expect=spec.games)
    masks = carry_masks(err1, [j["name"] for j in base_jobs])

    # ---- the per-arm decision. -----------------------------------------------------------------
    db = {c.get("name"): c for c in json.load(open(CARDS_JSON))["cards"]}
    model_feats = model_split_features(spec.value_profile)
    base_nums = json.load(open(decks["base"][1]))
    verify_every = spec.carry_verify_every
    skip_of = {}
    for j in other_jobs:
        tag = j.get("__tag")
        if tag is None or tag not in spec.arms:
            continue                                  # a --with-floor bracket cell: never carried
        if tag not in carry_report["eligible"] and tag not in carry_report["refused"]:
            mask, reasons = carry_eligibility(spec, tag, base_nums, json.load(open(decks[tag][1])),
                                              db, model_feats)
            if reasons:
                carry_report["refused"][tag] = reasons
            else:
                carry_report["eligible"][tag] = mask
        mask = carry_report["eligible"].get(tag)
        if mask is None:
            continue
        bj = spec.jname(j.get("__fmt", ""), "base")
        if bj not in masks or len(masks[bj]) != spec.games:
            raise SystemExit(f"index-carry: base cell {bj} emitted {len(masks.get(bj, {})):,} of "
                             f"{spec.games:,} masks -- refusing to skip anything on a partial record")
        skip, sample, forced = carry_skip_set(masks[bj], mask, verify_every)
        skip_of[j["name"]] = (skip, sample, bj)
        carry_report["skipped"][j["name"]] = len(skip)
        carry_report["forced"][j["name"]] = forced

    # ---- WAVE 2: every other cell, with its skip list. -----------------------------------------
    total_skipped = sum(len(s) for s, _, _ in skip_of.values())
    total_games = len(other_jobs) * spec.games
    print(f"index-carry wave 2/2: {len(other_jobs)} cell(s), "
          f"{total_games - total_skipped:,} of {total_games:,} games "
          f"({100.0 * total_skipped / total_games:.1f}% skipped)")
    expect = {}
    w2 = []
    for j in other_jobs:
        jj = strip(j)
        if j["name"] in skip_of:
            skip = sorted(skip_of[j["name"]][0])
            if skip:
                jj["skip_games"] = skip
        expect[j["name"]] = spec.games - len(jj.get("skip_games", []))
        w2.append(jj)
    out2 = run_batch(w2, spec.out, f"{spec.stem}.{label}", spec.threads, env,
                     pin_deck=spec.base_path)
    got.update(score(out2, [j["name"] for j in w2], spec.maxturn, expect=expect))

    # ---- THE VERIFICATION, and it is not optional. ---------------------------------------------
    # The held-back sample games were skippable but were PLAYED. If the proof is right their win
    # turns equal base's exactly. A mismatch means a precondition is wrong -- not that the sample is
    # noisy -- so it is a hard failure with the games named, never a warning.
    bad = []
    for name, (skip, sample, bj) in skip_of.items():
        for gi in sorted(sample):
            if gi in got.get(name, {}) and got[name][gi] != got[bj][gi]:
                bad.append(f"    {name} gi={gi}: arm wt={got[name][gi]} but base wt={got[bj][gi]}")
        carry_report["verified"][name] = len(sample)
    if bad:
        raise SystemExit(
            "INDEX-CARRY VERIFICATION FAILED -- a game the carry would have skipped did NOT match "
            "base.\n  The skip is UNSOUND for this spec; every number from this run is suspect.\n"
            + "\n".join(bad[:20])
            + f"\n  ({len(bad)} mismatch(es) over {sum(len(s) for _, s, _ in skip_of.values())} "
              f"verification games.)\n"
              "  Most likely: a library read this driver does not know about, or an arm that passed "
              "the\n  pip/model preconditions but changes something else the search reads over the "
              "library.")

    # ---- fill the skipped games in from base. --------------------------------------------------
    fill = {}
    for name, (skip, _sample, bj) in skip_of.items():
        fill[name] = {}
        for gi in skip:
            got[name][gi] = got[bj][gi]
            fill[name][str(gi)] = got[bj][gi]
    # ...AND PERSIST THE FILL, because a later `--confirm` re-reads this run's `.err` LOG rather than
    # this function's return value. A carried arm's log is deliberately short one `[win]` line per
    # skipped game, so without this file the confirm would pair on the PLAYED games only -- i.e. it
    # would silently drop exactly the games the carry proved were ties, which is the subset most
    # favourable to finding an effect. That would turn a performance feature into a measurement bias,
    # and it would not look like one.
    json.dump({"fill": fill, "report": {k: v for k, v in carry_report.items() if k != "eligible"},
               "eligible": {k: f"{bin(v).count('1')} changed slots" for k, v in
                            carry_report["eligible"].items()},
               "games": spec.games, "verify_every": verify_every},
              open(os.path.join(spec.out, f"{spec.stem}.{label}.carryfill.json"), "w"), indent=1)
    return got, carry_report


def merge_carryfill(got, out, stem, label):
    """Re-attach a carried run's skipped games when re-reading its log. -> number of games added.

    See the note in run_with_carry: the log is short by design, so every reader of a PAST run's
    `.err` has to come through here or it is comparing a biased subset."""
    p = os.path.join(out, f"{stem}.{label}.carryfill.json")
    if not os.path.exists(p):
        return 0
    n = 0
    for job, games in (json.load(open(p)).get("fill") or {}).items():
        if job not in got:
            continue
        for gi, wt in games.items():
            if int(gi) not in got[job]:
                got[job][int(gi)] = wt
                n += 1
    return n


def report_carry(rep, games):
    """Print what the carry did, including what it REFUSED and why."""
    if not rep["eligible"] and not rep["refused"]:
        return
    print("\nindex-carry:")
    for tag, mask in sorted(rep["eligible"].items()):
        print(f"  {tag:22s} CARRIED   {bin(mask).count('1')} changed slot(s)")
    for tag, reasons in sorted(rep["refused"].items()):
        print(f"  {tag:22s} not carried:")
        for r in reasons:
            print(f"      {r}")
    if rep["skipped"]:
        tot = sum(rep["skipped"].values())
        run = len(rep["skipped"]) * games - tot
        print(f"  skipped {tot:,} of {len(rep['skipped']) * games:,} games on the carried cells "
              f"({100.0 * tot / (len(rep['skipped']) * games):.1f}%); {run:,} played")
        for name in sorted(rep["forced"]):
            f = rep["forced"][name]
            print(f"      {name:26s} forced to play: access {f['access']:,}  tutor {f['tutor']:,}"
                  f"  whole-library-read {f['wlr']:,}   verified {rep['verified'].get(name, 0):,}")
        print("  VERIFIED: every verification game's win turn matched base exactly (a mismatch is a "
              "hard failure, not a warning).")


def paired(got, a, b):
    """(mean delta b-a, se, n, %identical) over the game indices both arms finished."""
    common = sorted(set(got[a]) & set(got[b]))
    D = [got[b][g] - got[a][g] for g in common]
    n = len(D)
    se = st.pstdev(D) / math.sqrt(n) if n else float("nan")
    return st.mean(D) if n else float("nan"), se, n, 100 * sum(1 for x in D if x == 0) / n if n else 0.0


class Spec:
    """The spec file, resolved: base decklist, its numbering, and every combination's card counts."""

    def __init__(self, path):
        s = json.load(open(path))
        self.raw      = s
        self.raw_path = os.path.abspath(path)
        self.games   = int(s.get("games", 20000))
        self.seed    = int(s.get("seed", 910000))
        self.maxturn = int(s.get("max_turns", 8))
        # FORMAT axis (2-Headed Giant): "starting_life": 30 + "opponent_heads": 2, the same two
        # manifest keys test/regression.sh's <deck>2hg cases set (core/GameSetup.h). Applied
        # IDENTICALLY to every arm, so the format is part of the shared apparatus and cancels out of
        # the delta exactly like the play settings do. Unset -> the keys are absent from every job
        # and the manifest is byte-identical to before.
        #
        # THE CAVEAT THIS CANNOT FIX, and it must be disclosed by the caller: a deck's keep table and
        # value leaf are fitted at ONE format. The value leaf's cross-combination transfer argument
        # (its features are generic and not card-indexed) does NOT extend across formats, where
        # OppLife/OppCreatures stop being single-opponent scalars. Running a 20-life-fitted apparatus
        # at 2HG is what the regression suite's 2hg cases already do (a recorded user decision), and
        # it is SYMMETRIC across arms so the DELTA stays meaningful -- but the absolute level is not
        # comparable to a 20-life screen's, and a format-native apparatus would be a separate build.
        self.starting_life  = s.get("starting_life")
        self.opponent_heads = s.get("opponent_heads")
        # ... and "formats" makes the format a per-ARM axis instead of a property of the whole spec:
        #
        #   "formats": {"std": {"starting_life": 20, "opponent_heads": 1},
        #               "2hg": {"starting_life": 30, "opponent_heads": 2}}
        #
        # Every combination is then instantiated ONCE PER FORMAT -- job `2hg::final` -- and each one's
        # delta is taken against its OWN format's base, since a 20-life base and a 2HG base are not the
        # same measurement and pairing across them would be meaningless.
        #
        # WHY IT EXISTS: the alternative is one invocation per format, which is precisely the
        # "one batch per arm/variant" shape CLAUDE.md's pooling rule forbids -- two queues, two
        # load-imbalance tails, and no shared apparatus fingerprint. Here both formats' games sit in
        # ONE `mtg --batch`, so the box drains to a single tail and the two formats are guaranteed to
        # have run under the same table, the same value leaf and the same binary.
        #
        # It does NOT fix the caveat above (the apparatus is still fitted at one format) -- it makes
        # the asymmetry impossible to forget, because both formats are in one output.
        # Per-arm heurarm levers (see job()). Validated here rather than at use: an unknown
        # TAG is a silent no-op otherwise, which reads as "the lever arm was measured" while
        # the job actually ran the baseline -- the same corruption BatchRunner throws on for an
        # unknown FLAG NAME. The flag names themselves are checked by the engine.
        self.arm_flags = s.get("arm_flags") or {}
        if not isinstance(self.arm_flags, dict):
            raise SystemExit("\"arm_flags\" must be an object of tag -> {ENV_NAME: bool}")
        for t, f in self.arm_flags.items():
            if not isinstance(f, dict) or any(not isinstance(v, bool) for v in f.values()):
                raise SystemExit(f"arm_flags[{t!r}]: must be an object of ENV_NAME -> bool")
        # INDEX CARRY ("index_carry": true, default OFF). Skips the games that provably cannot play
        # differently from base -- see the block above paired(). Default off because it is a
        # SOUNDNESS-gated optimisation, not a free one: it refuses per arm, and an arm that fails a
        # precondition runs in full, so turning it on can only make a run cheaper or identical. It is
        # still opt-in, because a screen's whole output is a number and a new mechanism between the
        # engine and that number should be asked for rather than assumed.
        self.index_carry = bool(s.get("index_carry", False))
        # How often to HOLD BACK a skippable game and play it anyway, as the identity check. Every
        # 50th by default (~2% of the saving) -- cheap enough to be unconditional, which is the
        # point: the proof is checked against the engine on real games of every carried arm, in
        # every run, not once at review time. 0 disables and is deliberately NOT offered as a
        # tuning knob; use it only to reproduce a failure.
        self.carry_verify_every = int(s.get("carry_verify_every", 50))
        self.formats = s.get("formats")
        if self.formats:
            if self.starting_life is not None or self.opponent_heads is not None:
                raise SystemExit("\"formats\" replaces the spec-level starting_life/opponent_heads; "
                                 "setting both would leave it ambiguous which one a job ran under")
            for lbl, f in self.formats.items():
                if "::" in lbl:
                    raise SystemExit(f"format label {lbl!r} may not contain '::' (the job separator)")
                bad = set(f) - {"starting_life", "opponent_heads"}
                if bad:
                    raise SystemExit(f"format {lbl!r}: unknown key(s) {', '.join(sorted(bad))}")
        else:
            # One unnamed format carrying whatever the spec set -- job names, manifests and every
            # downstream key stay byte-identical to a spec that never heard of this axis.
            self.formats = {"": {k: v for k, v in
                                 (("starting_life", self.starting_life),
                                  ("opponent_heads", self.opponent_heads)) if v is not None}}
        self.threads = int(s.get("threads", 0))
        self.base_path = s["base"] if os.path.isabs(s["base"]) else os.path.join(ROOT, s["base"])
        self.deck  = read_decklist(self.base_path)
        # THE SIDEBOARD IS PART OF THE DECK when anything wishes for it. LoadDeckCounts defaults to
        # board="main", so every arm decklist was written WITHOUT a side zone -- which turns a Living
        # Wish into a blank and, worse, silently deletes whatever the base kept back there. On
        # EldraziDisplacerFlicker that is the deck's only two repeatable mana sinks (Essence Depleter,
        # Dimensional Infiltrator), so a screen of "should we maindeck a sink?" would have compared an
        # arm holding one against a base holding NONE -- biased towards the change under test, in
        # silence. Same bug class as the scenario harness never dealing the wish pool (analysis doc
        # section 12g). Carried through unchanged: no combination may edit it, because a sideboard
        # count is not one of the knobs a screen turns.
        self.side  = read_decklist(self.base_path, board="side")
        self.counts = {n: c for c, n in self.deck}
        self.nums   = base_numbering(self.deck)
        # The arm decklists are always written as <name>.txt, whatever the base's format: the engine
        # reads both, and the STEM is what matters -- mtg-analyze derives the keep table's filename
        # from the decklist's stem, so an arm named anything else would generate `<other>.keepmodel…`.
        self.name   = os.path.splitext(os.path.basename(self.base_path))[0]   # profile/sidecar stem
        # DO NOT fold this into `stem`. It was `self.stem` until 2026-09-18, and the per-RUN
        # namespacing added below (line ~601) then OVERWROTE it with the spec's basename -- so an arm
        # decklist got written as `<specfile>` and mtg-analyze, which derives BOTH the keep table's
        # filename and the play-profile sibling it looks for from the decklist's stem, went hunting
        # for `<specfile>.profile.json` while the copied sidecar sat there as `<name>.profile.json`.
        # That broke `--floor` / `--with-floor` outright for every spec not named `<DeckName>.json`
        # ("keep-gen: no play profile beside the decklist"), which is to say almost all of them.
        self.deck_stem = self.name + ".txt"
        # Every scratch path is namespaced by DECK. Keying them on the arm tag alone (logs/deckcmp/
        # base/) meant two specs over different decks shared `base/`, and `numbering.json` is written
        # per arm but read by the engine when the JOB runs -- so a second invocation between a floor
        # bracket's table generation and its batch silently replaced the first run's numbering. It
        # cost a 20-minute generation, and it only failed LOUDLY because the two decks had disjoint
        # card names; two specs over the SAME deck would have mis-numbered in silence.
        self.out = os.path.join(OUT, self.name)
        # ... and the per-RUN artifacts are namespaced by the SPEC, because `out` is keyed on the
        # DECK. Two specs over one deck (a 2HG screen and its 20-life twin, a Serra sweep and an
        # Ocelot sweep) otherwise overwrite each other's `screen.fingerprint.json` /
        # `.results.json`, and the loser is a later `--confirm`: it reads whatever screen wrote last
        # and compares a held-out block against the wrong run. That is the residual half of the
        # hazard the note above records -- per-deck directories fixed two DECKS colliding, not two
        # SPECS. Hit for real 2026-09-15: a 20-life twin clobbered the 2HG screen's fingerprint and
        # the confirm refused, correctly, on a format mismatch that was pure stale bookkeeping.
        self.stem = os.path.splitext(os.path.basename(self.raw_path))[0]
        self.arms = {"base": dict(self.counts)}
        for tag, ov in s["combinations"].items():
            c = dict(self.counts)
            c.update({k: int(v) for k, v in ov.items()})
            self.arms[tag] = {k: v for k, v in c.items() if v > 0}
        # Cards no arm's base holds -- everything the introduced-card pre-flight is about.
        self.introduced = sorted({c for a in self.arms.values() for c in a} - set(self.counts))
        # arm_flags tags are checked HERE, where the combination names are finally known. An unknown
        # tag would otherwise be a silent no-op, which reads as "the lever arm was measured" while
        # that job actually ran the baseline -- exactly the corruption BatchRunner throws on for an
        # unknown flag NAME, so the tag side gets the same treatment.
        unknown = sorted(set(self.arm_flags) - set(self.arms))
        if unknown:
            raise SystemExit(f"arm_flags names no such combination: {', '.join(unknown)}\n"
                             f"  known: {', '.join(sorted(self.arms))}")
        # PAIRING REFERENCE ("parent": {"<tag>": "<ref tag>"}, "centre": "<tag>"; both optional).
        # Every arm is numbered against ONE reference arm and inherits that arm's numbers; by default
        # the reference is base, which is exactly the pre-2026-10-22 behaviour (byte-identical
        # numbering for a spec that names neither key). Base-relative numbering pairs each arm with
        # BASE perfectly, but says nothing about two arms against EACH OTHER: two arms far from base
        # that differ from each other by one swap had their other added cards dealt out in
        # alphabetical order against base, so on round 15 of the SelesnyaLifegain screen FINAL_hh
        # (2 Heroes' Reunion) and FINAL_rr (2 Rest for the Weary) differed in SIX numbers instead of
        # two. Card numbers key the shuffle, so they were dealt different cards: ~97% of their
        # discordant games came from that, and the arm-vs-arm se was 4-8x a slot-paired rerun's
        # (std -0.0082 +-0.0030 vs -0.0011 +-0.0004). Unbiased, but needlessly noisy.
        # Declaring a reference numbers the arm against THAT arm's numbering (which itself came from
        # its own reference, ... down to base), so the arm and its reference differ in exactly the
        # copies that differ, and two siblings of one reference differ only where their edits do.
        # "centre" is the shorthand for a centre-plus-census round: every arm the "parent" map does
        # not name takes the centre as its reference (the centre itself stays on base unless named).
        # The PRICE, printed per arm by report_slot_alignment(): numbering against a reference can
        # cost alignment against base when the arm undoes part of its reference's edit (it puts back
        # a card the reference cut). It never moves the base-relative ESTIMATE, only its noise.
        par, centre = s.get("parent") or {}, s.get("centre")
        if not isinstance(par, dict):
            raise SystemExit("\"parent\" must be an object of tag -> reference tag")
        if centre is not None and (centre not in self.arms or centre == "base"):
            raise SystemExit(f"\"centre\" {centre!r} is not a combination")
        for tag, ref in par.items():
            if tag not in self.arms or tag == "base":
                raise SystemExit(f"\"parent\" names an unknown combination: {tag}")
            if ref not in self.arms:
                raise SystemExit(f"\"parent\" {tag}: {ref!r} is not a combination (or \"base\")")
            if ref == tag:
                raise SystemExit(f"\"parent\" {tag}: an arm cannot be its own reference")
        self.parent = {t: par.get(t, centre if centre not in (None, t) else "base")
                       for t in self.arms if t != "base"}
        for tag in self.parent:
            seen, t = [tag], self.parent[tag]
            while t != "base":
                if t in seen:
                    raise SystemExit("\"parent\" cycle: " + " -> ".join(seen + [t]))
                seen.append(t)
                t = self.parent[t]
        self._numbering = {"base": self.nums}
        # Optional per-arm {removed card: added card}. Only the numbering reads it; it never changes
        # what a combination IS (that is the counts), only which slots the new copies inherit. It is
        # RELATIVE TO THE ARM'S REFERENCE (base unless "parent"/"centre" says otherwise), since the
        # slots it hands out are the ones the arm frees against that reference.
        self.replace = s.get("replace", {})
        for tag, m in self.replace.items():
            if tag not in self.arms:
                raise SystemExit(f"\"replace\" names an unknown combination: {tag}")
            ref = self.parent.get(tag, "base")
            rc, rel = self.arms[ref], ("" if ref == "base" else f" relative to its reference {ref!r}")
            for src, dst in m.items():
                if self.arms[tag].get(src, 0) >= rc.get(src, 0):
                    raise SystemExit(f"\"replace\" {tag}: {src} is not reduced{rel}, so it frees nothing")
                if self.arms[tag].get(dst, 0) <= rc.get(dst, 0):
                    raise SystemExit(f"\"replace\" {tag}: {dst} is not increased{rel}, so it needs nothing")
        # PER-ARM ALIAS ("arm_alias": {"<tag>": {"<introduced card>": "<host card>"}}). The approved
        # no-regeneration route for a card the shipped table does not bucket is to alias it into the
        # bucket of the card it replaces (scripts/alias_card_into_bucket.py). One aliased table serves
        # a whole spec only while every introduced card has ONE host across all arms; a screen that
        # tries a new card in several slots (Hydra for Courser in one arm, for Cultivate in another)
        # needs the host to differ PER ARM. So each arm with an alias map gets its own copy of the
        # shipped table with the new names added to its hosts' buckets, beside its own copy of the
        # play profile. The base arm keeps the unaliased table, and since aliasing only adds names
        # the base never holds, base plays under any of these tables exactly as under the shipped one.
        self.arm_alias = s.get("arm_alias") or {}
        for tag, m in self.arm_alias.items():
            if tag not in self.arms or tag == "base":
                raise SystemExit(f"\"arm_alias\" names no such combination: {tag}")
            for new, host in m.items():
                if new in self.counts:
                    raise SystemExit(f"\"arm_alias\" {tag}: {new} is in the base deck, so it is "
                                     "already bucketed")
                if self.arms[tag].get(new, 0) <= 0:
                    raise SystemExit(f"\"arm_alias\" {tag}: the arm does not play {new}")
                if host not in self.counts:
                    raise SystemExit(f"\"arm_alias\" {tag}: host {host} is not in the base deck")
        # Resolve the apparatus the way the ENGINE would if it were left to auto-detect: sibling of
        # the decklist, by stem. Leaving these to the spec made the load-bearing thing optional, and
        # an omitted `profile` reads exactly like a deliberate one (it is not -- see the header).
        self.profile       = self.path("profile")       or self.sibling(".profile.json")
        self.value_profile = self.path("value_profile") or self.sibling(".value.json")
        # The deck's BUCKET RULING travels with the apparatus for exactly the reason the profile
        # does (see the copy sites below). `<stem>.buckets.json` is resolved by mtg-analyze off the
        # DECKLIST it is handed, and an arm's own table is generated from a scratch decklist in the
        # arm directory -- so without copying it in, every generated table is fit to a BUCKETING WE
        # DO NOT SHIP. That is not hypothetical: WhiteKnights' ruling merges Basri into the
        # Dauntless/Venerable bucket, and the table generated without it puts him in a bucket of his
        # own (K 13 -> 14), which round T measured as a spurious +0.0038 on play that was 100.0%
        # identical. Sibling of the DECKLIST, never the profile: a ruling belongs to the deck.
        self.bucket_policy = self.path("bucket_policy") or self.sibling(".buckets.json")
        if self.bucket_policy and not os.path.exists(self.bucket_policy):
            self.bucket_policy = None
        # "ladder_rig": true restores the pre-2026-09-02 screening rig (model attached but NEVER
        # deciding). Default false = the model decides, exactly as shipped play does. See job().
        self.ladder_rig    = bool(s.get("ladder_rig", False))

        # PLAY SETTINGS COME FROM THE DECK, not from a constant here. Every deck's value model carries
        # a `value_play` block that IS its adopted, measured policy (burn: d6/b20, escalation_cap 6,
        # fitted jointly with value_trust_depth 5; Goblins: d6/b40), and several carry a cheaper
        # `mull_gen_*` pair the deck's owners already accepted for rollout work (Goblins d3/b10).
        # Two legitimate choices, and they are the deck's own numbers either way:
        #   "play": "quality"  (default) -- the adopted play policy; the screen then measures the deck
        #                                   as it is actually played, so its number means something
        #                                   outside the screen.
        #   "play": "speed"             -- the mulligan-generation policy: cheaper, and already
        #                                   sanctioned for this deck rather than invented here.
        # Pinning `depth`/`budget_ms` in the spec still works but is now an explicit OVERRIDE: the
        # engine THROWS if a depth is passed while value_play drives, so it needs
        # `ignore_play_profile`, which is exactly the flag this driver used to set on every job while
        # forcing d5/b20 -- screening burn one depth below the depth burn ships.
        self.play_mode = s.get("play", "quality")
        vp = {}
        if self.value_profile and os.path.exists(self.value_profile):
            try:
                vp = json.load(open(self.value_profile)).get("value_play") or {}
            except Exception:
                vp = {}
        drives = bool(vp.get("enabled")) and int(vp.get("target_depth", 0)) > 0
        if "depth" in s or "budget_ms" in s:
            self.depth, self.budget = int(s.get("depth", 5)), int(s.get("budget_ms", 20))
            self.pin_play, self.play_source = True, "spec (OVERRIDES the deck's policy)"
        elif self.play_mode == "speed":
            # Mirrors ValuePlay::MullGenDepth/MullGenBudgetMs: explicit mull_gen_*, else the play
            # numbers, else the built-in default.
            self.depth  = int(vp.get("mull_gen_depth") or vp.get("target_depth") or 5)
            self.budget = int(vp.get("mull_gen_budget_ms") or vp.get("budget_ms") or 20)
            self.pin_play, self.play_source = True, "value_play.mull_gen (speed)"
        elif drives:
            self.depth, self.budget = int(vp["target_depth"]), int(vp.get("budget_ms") or 20)
            self.pin_play, self.play_source = False, "value_play (the deck's adopted policy)"
        else:
            self.depth, self.budget = 5, 20
            self.pin_play, self.play_source = False, "engine default (this deck has no adopted policy)"

    def sibling(self, ext):
        p = os.path.join(os.path.dirname(self.base_path), self.name + ext)
        return p if os.path.exists(p) else None

    def path(self, key):
        p = self.raw.get(key)
        return (p if not p or os.path.isabs(p) else os.path.join(ROOT, p))

    def write_arm(self, tag, outdir):
        """Materialise one arm's decklist + inherited numbering. -> (deck path, numbering path)."""
        counts = self.arms[tag]
        os.makedirs(outdir, exist_ok=True)
        ordered  = [(counts[n], n) for _, n in self.deck if counts.get(n)]
        ordered += [(counts[n], n) for n in sorted(set(counts) - set(self.counts))]
        dp = os.path.join(outdir, self.deck_stem)
        open(dp, "w").write(decklist_body(ordered, self.side))
        np_ = os.path.join(outdir, "numbering.json")
        json.dump(self.numbering(tag), open(np_, "w"), indent=0)
        return dp, np_

    def numbering(self, tag):
        """This arm's card numbering: inherited from its reference arm's (see "parent" above), which is
        base unless the spec declares otherwise -- so with no declaration this is exactly
        inherit_numbering(base) as it has always been."""
        if tag not in self._numbering:
            ref = self.parent[tag]
            self._numbering[tag] = inherit_numbering(self.numbering(ref), self.arms[ref],
                                                     self.arms[tag], self.replace.get(tag))
        return self._numbering[tag]

    def jname(self, fmt, tag):
        """Job name for one (format, combination) cell. The unnamed format keeps the bare tag, so a
        single-format spec's manifest, logs and `--confirm` bookkeeping are unchanged."""
        return tag if not fmt else f"{fmt}::{tag}"

    def job(self, name, deck, numbering, profile, seed=None, fmt="", tag=None):
        j = {"name": name, "deck": deck, "deck_numbering": numbering,
             "games": self.games, "seed": self.seed if seed is None else seed,
             "max_turns": self.maxturn}
        # PER-ARM HEURARM LEVERS: "arm_flags": {"<tag>": {"MTG_X": true, ...}}. BatchRunner already
        # accepts a per-job "flags" object (ParseJob -> heurarm::SlotOf, and an unknown name THROWS
        # rather than being ignored), so this is plumbing an existing engine capability through the
        # driver rather than a new mechanism.
        #
        # WHY IT EXISTS: without it an engine-lever A/B cannot share a batch with a decklist screen,
        # because run_batch's `env` is process-wide -- so pricing a lever meant a SECOND pooled run,
        # i.e. a second load-imbalance tail and a second apparatus build, which is the shape
        # CLAUDE.md's pooling rule exists to prevent. With it, "does this lever change the card's
        # value" and "which card wins this slot" answer in ONE queue against ONE base.
        #
        # Two arms MAY carry identical card counts and differ only in flags (that is the point: the
        # lever's effect on one decklist is the difference of their two deltas against the shared
        # base). Each still gets its own scratch directory and its own numbering, so nothing collides.
        if tag is not None and self.arm_flags.get(tag):
            j["flags"] = dict(self.arm_flags[tag])
        # The format's keys. With one (unnamed) format these are the spec-level values and land on
        # every job identically, as before; with several, each job carries its own -- which is the
        # only per-arm asymmetry the driver permits, and it is declared, not inferred.
        for k, v in self.formats[fmt].items():
            j[k] = int(v)
        if self.pin_play:
            # ResolvePlaySettings THROWS on an explicit depth while value_play drives, so a pinned
            # depth must say so. Omitting both is what lets the engine resolve the deck's own policy
            # (it prints `[play] <job> depth=.. budget=..ms source=..` per job either way).
            j.update({"depth": self.depth, "budget_ms": self.budget, "ignore_play_profile": True})
        if profile:
            j["profile"] = os.path.relpath(profile, ROOT)
        else:
            # No `profile` key does NOT mean "no profile": BatchRunner::ParseJob auto-detects
            # <deck>.profile.json beside the DECK, and the arm decklists live in a scratch directory
            # that has none -- so the job silently gets DefaultProfile() and plays a deck we do not
            # ship. Only reachable via "allow_no_profile"; the inert key records that in the manifest,
            # so a later reader can tell the hatch apart from the bug.
            j["_no_profile_deliberate"] = True
        if self.value_profile:
            j["value_profile"] = os.path.relpath(self.value_profile, ROOT)
            if self.ladder_rig:
                # LEGACY RIG (opt-in via spec "ladder_rig": true). Ladder mode: the model makes
                # warm-up passes cheap and the COMMITTED pass stays pure heuristic, so the committed
                # decision is provably independent of the model and one pool model can serve every
                # combination without re-validating per combination.
                #
                # Off by default since 2026-09-02, because that proof is bought at a price nobody had
                # priced: measured on Mirrorwing over 20,000 games, this configuration plays 0.079 t
                # WORSE than letting the model decide, at 1.30x the wall clock -- and pure rollout
                # leaves beat it at every equal-wall point, so it is not even the best model-free
                # option. Kept as a hatch for re-checking a suspicious screen under the old rig.
                j["value_model"] = False
                j["ladder_value_leaf"] = True
            # DEFAULT: let the model decide, exactly as shipped play does. What the rig was avoiding
            # -- a base-fitted model flattering the base arm -- is not a thing the leaf can do: the
            # MidGameFeature vector is a fixed enum with NO card-name feature, and at a leaf the plan
            # is empty so every card-aware Plan* term (incl. PlanBaselineEval) is 0. A same-category
            # swap moves no composition count either. Measured four ways on the Oracle's swap: own
            # model +0.0280, a DRAGONS model +0.0282, rollout +0.0295, legacy rig +0.0291 -- the
            # wrong-deck model differs from the own-deck model by +0.0001 +-0.0003.
        return j


def profile_scores(path):
    """The card names a profile carries a card_scores entry for (empty set if it has none)."""
    if not path or not os.path.exists(path):
        return set()
    return set((json.load(open(path)).get("card_scores") or {}))


def preflight(spec):
    """Everything that must be true before a game is worth running -- and the only part of the loop
    that can need a human or an AI. It REFUSES: a screen that runs anyway does not fail, it answers a
    different question, and it answers it with a plausible-looking number.

    -> {"missing", "gaps", "unscored"} for the caller to act on."""
    if not spec.profile and not spec.raw.get("allow_no_profile"):
        raise SystemExit(
            f"no play profile for {spec.raw['base']}\n"
            f"  looked for: {os.path.join(os.path.dirname(spec.base_path), spec.name + '.profile.json')}\n"
            "  Without one every arm loads MulliganProfile::DefaultProfile() and plays a deck we do\n"
            "  not ship (on slivers that zeroes vial_target_mv and inflated a measured effect 2.6x).\n"
            "  Generate it with scripts/analyze_deck.py, or set \"allow_no_profile\": true if this deck\n"
            "  genuinely has none yet -- in which case every arm is equally wrong, which is at least\n"
            "  symmetric.")

    implemented = LoadImplementedNames(Path(CARDS_JSON))
    missing = sorted({c for a in spec.arms.values() for c in a} - implemented)
    # Only INTRODUCED cards are gap-scanned. The base deck's cards came through analyze-deck already
    # and are in every arm, so re-litigating them here would block screens over a decision that was
    # taken elsewhere; a newly named card has had no such review.
    gaps = [c for c in CheckExistingCoverage([c for c in spec.introduced if c in implemented],
                                             Path(CARDS_JSON)) if c.get("status") == "partial"]
    # With no profile at all there is nothing to be missing FROM: DefaultProfile carries no
    # card_scores, and AIEngine skips the hand-score gate entirely when the map is empty -- so every
    # arm is scored the same (badly, but symmetrically) and there is no asymmetry to repair.
    unscored = [] if not spec.profile else [
        c for c in spec.introduced if c in implemented and c not in profile_scores(spec.profile)]
    return {"missing": missing, "gaps": gaps, "unscored": unscored}


def refuse_on_cards(pf):
    """The two pre-flight findings a machine cannot resolve. Both hand off to analyze-deck."""
    if pf["missing"]:
        raise SystemExit(
            "these cards are not implemented: " + ", ".join(pf["missing"]) + "\n\n"
            "  A screen cannot introduce a card the engine does not know -- CardDatabase throws\n"
            "  \"Unknown card template\" inside the pooled batch, taking every arm's games with it.\n"
            "  Implementing one is the AI's job, not this driver's, and it has a route:\n\n"
            "    1. python3 scripts/analyze_deck.py <base decklist> --coverage-only\n"
            "    2. read .claude/skills/mtg-rules.md, implement each card into\n"
            "       src/cards/data/cards.json from its ORACLE TEXT, then review it against the skill\n"
            "    3. ./build.sh   (a card added to cards.json is data, but the pre-flight reads the\n"
            "       same file the engine does, so a typo shows up here first)\n"
            "    4. re-run this screen\n\n"
            "  Implementation is a one-time cost per CARD; screening is the per-COMBINATION loop.")
    if pf["gaps"]:
        lines = [f"    {g['card']}: " + "; ".join(g["gaps"]) for g in pf["gaps"]]
        raise SystemExit(
            "introduced cards with implementation gaps:\n" + "\n".join(lines) + "\n\n"
            "  This is analyze_deck.py's own oracle-text scan (--coverage-only uses it to exit 1).\n"
            "  Screening a partially-implemented card measures the part that IS implemented and\n"
            "  reports it as the card. Either finish the implementation, or record the deliberate\n"
            "  simplification as a [bracket note] in the card's oracle_text -- which is what the\n"
            "  scan treats as a signed-off deferral rather than a gap.\n"
            "  \"allow_card_gaps\": true screens anyway, knowing the answer is about a proxy.")


def edited_cards(spec):
    """Every card whose count differs from the base in ANY arm -- BOTH sides of every edit."""
    out = set()
    for a in spec.arms.values():
        for n in set(a) | set(spec.counts):
            if a.get(n, 0) != spec.counts.get(n, 0):
                out.add(n)
    return sorted(out)


def modeling_notes(cards):
    """-> {card: [bracket notes]} from oracle_text, for the cards an edit touches.

    A [bracket note] is a signed-off modeling simplification (analyze-deck's convention). Within one
    deck it is symmetric and harmless; across the two sides of an EDIT it is the asymmetry no guard
    can absorb -- a screen comparing a fully-modelled card against a partly-modelled one reports a
    number that will not say so. Surfacing the notes mechanically leaves only the judgement (does
    the missing rider matter for THIS question?) to the reader, instead of the finding itself."""
    db = {c.get("name"): c for c in json.load(open(CARDS_JSON))["cards"]}
    out = {}
    for n in cards:
        notes = re.findall(r"\[([^\]]+)\]", (db.get(n) or {}).get("oracle_text") or "")
        if notes:
            out[n] = notes
    return out


def lever_refs(spec, cards):
    """Where existing logic knows an edited card BY NAME. -> {card: [where, ...]}, report-only.

    The quality-gap map for a modification, cheap because it is a scan, not a re-analysis:
      * the deck's play profile outside card_scores (e.g. required_pieces) -- a lever the play
        depends on, naming a card an arm may no longer hold;
      * the provider sources -- an archetype heuristic literally naming the card.
    A REMOVED card that is named somewhere = that logic goes inert on the arm that cut it (fine,
    but worth knowing when reading the delta). An INTRODUCED card named NOWHERE = the search plays
    it, but no archetype heuristic or profile lever knows it exists -- generic handling, which is
    exactly the provider tweak the modification may be asking for."""
    hits = {n: [] for n in cards}
    if spec.profile and os.path.exists(spec.profile):
        def walk(node, path):
            if isinstance(node, dict):
                for k, v in node.items():
                    if k == "card_scores":       # handled by the pooled-profile route
                        continue
                    if k in hits:
                        hits[k].append(f"profile:{path}{k}")
                    walk(v, f"{path}{k}.")
            elif isinstance(node, list):
                for i, v in enumerate(node):
                    walk(v, f"{path}{i}.")
            elif isinstance(node, str) and node in hits:
                hits[node].append(f"profile:{path[:-1]}")
        walk(json.load(open(spec.profile)), "")
    for src in ("src/ai/DecisionProviders.cpp", "src/ai/DecisionProviders.h"):
        try:
            for ln, line in enumerate(open(os.path.join(ROOT, src)), 1):
                for n in cards:
                    if f'"{n}"' in line:
                        hits[n].append(f"{src}:{ln}")
        except OSError:
            pass
    return {n: h for n, h in hits.items() if h}


def report_gaps(spec):
    """The modification-analysis report: quality gaps in EXISTING logic for the edited card set.
    Report-only (nothing here refuses) and incremental (scans, never a re-analysis)."""
    edited = edited_cards(spec)
    notes = modeling_notes(edited)
    if notes:
        print("\nmodeling notes on edited cards ([bracket note] = signed-off simplification):")
        for n in sorted(notes):
            for note in notes[n]:
                print(f"  {n}: {note}")
        print("  A note on ONE side of an edit compares a fully-modelled card against a partly-"
              "\n  modelled one; the delta will not say so. Judge whether the missing rider matters"
              "\n  for this question.")
    refs = lever_refs(spec, edited)
    removed = {n for n in refs if any(a.get(n, 0) < spec.counts.get(n, 0)
                                      for a in spec.arms.values())}
    if refs:
        print("\nexisting logic that names an edited card:")
        for n in sorted(refs):
            where = ", ".join(refs[n][:6]) + (" ..." if len(refs[n]) > 6 else "")
            tag = "goes inert on arms that cut it" if n in removed else "lever sees the raised count"
            print(f"  {n} ({tag}): {where}")
    named = set(refs)
    generic = [n for n in spec.introduced if n not in named]
    if generic:
        print("\nintroduced cards NO archetype heuristic or profile lever names: "
              + ", ".join(generic)
              + "\n  (the search still plays them; if one underperforms expectation, the provider"
              "\n   tweak -- not a bigger screen -- is the likely next step)")


def classify_edited(spec, cards=None):
    """-> {card: {"control_based", "goldfish_credited", "arms": {tag: classification}}} for every card whose count
    differs between arms. Each card is classified in the deck context of EVERY arm that holds it (an arm's own
    counts: removing Enchanted Evening changes what Force of Vigor is), and is control-based if it is so in any of
    them. Cards not in cards.json are skipped (the pre-flight refuses those)."""
    import control_card_class as ccc
    cards = cards if cards is not None else ccc.load_cards(CARDS_JSON)
    per_arm = {tag: ccc.classify_counts(counts, cards) for tag, counts in spec.arms.items()}
    out = {}
    for n in edited_cards(spec):
        held = {tag: cl[n] for tag, cl in per_arm.items() if n in cl}
        if not held:
            continue
        out[n] = {"control_based": any(ccc.is_control_based(c) for c in held.values()),
                  "goldfish_credited": any(ccc.is_goldfish_credited(c) for c in held.values()),
                  "arms": held}
    return out


def _cls_line(n, c):
    fs, seen = [], set()
    for cl in c["arms"].values():
        for f in cl["findings"]:
            k = (f["kind"] + ("/" + f["variant"] if f["variant"] else ""), f["role"], f["source"])
            if k not in seen:
                seen.add(k)
                fs.append("%s %s (%s)%s" % (k[1], k[0], k[2], " goldfish-credited" if f.get("goldfish_credited")
                                             else ""))
    tag = "CONTROL-BASED" if c["control_based"] else ("goldfish-credited" if c["goldfish_credited"]
                                                      else ("incidental" if fs else "no finding"))
    return f"  {n}: {tag}" + (": " + "; ".join(fs) if fs else "")


def control_guard(spec, cards=None, verbose=True):
    """The control-scoring guard (USER Q11; docs/design/control-mode-stage2-report.md section 8). Runs right after
    preflight(). -> {"case", "control_cards", "classes", "modes"}; raises SystemExit when the screen must not run.

    1. a changed card is control-based (primary, not goldfish-credited) and the deck's modes marker has
       "control_score": true -> the control-scored mode decides and NO goldfish game runs. That route is not built
       into this driver yet (stage 2 is a report: scripts/control_replay.py), so this refuses with that message.
    2. a changed card is control-based and the deck has no control_score -> refuse (a goldfish-only verdict is not
       valid). There is no spec-level override (S4).
    3. no control-based card in the swap -> the goldfish screen decides; a control_score deck also owes the control
       sanity check (not built into this driver yet; reported).
    The classification of every changed card is always printed, so the USER can correct it."""
    import deck_registry
    classes = classify_edited(spec, cards)
    modes = deck_registry.deck_modes(spec.base_path)
    ctrl = sorted(n for n, c in classes.items() if c["control_based"])
    cs_on = modes.get("control_score") is True
    case = ("control_only" if cs_on else "refuse") if ctrl else ("goldfish_with_check" if cs_on else "goldfish")
    if verbose and classes:
        print("\ncontrol-scoring guard (stage-2 report section 8): classification of every changed card")
        for n in sorted(classes):
            print(_cls_line(n, classes[n]))
        why = {"control_only": "a control-based card is in the swap and the deck is control_score: the control "
                               "mode decides; goldfish not run",
               "refuse": "a control-based card is in the swap and the deck is not control_score: refused",
               "goldfish_with_check": "no control-based card in the swap: the goldfish screen decides; the deck is "
                                      "control_score, so a control sanity check is owed",
               "goldfish": "no control-based card in the swap: the goldfish screen decides"}[case]
        print(f"  case: {why}")
    desc = lambda n: "%s (%s, from %s)" % (n, ", ".join(sorted({
        f["kind"] + ("/" + f["variant"] if f["variant"] else "") for cl in classes[n]["arms"].values()
        for f in cl["findings"] if f["role"] == "primary" and not f.get("goldfish_credited")})), "; ".join(sorted({
            f["source"] for cl in classes[n]["arms"].values() for f in cl["findings"]
            if f["role"] == "primary" and not f.get("goldfish_credited")})))
    folder = os.path.dirname(spec.base_path)
    marker = modes.get("file") or os.path.join(folder, os.path.basename(folder) + ".modes.json")
    marker = os.path.relpath(marker, ROOT)
    if case == "refuse":
        raise SystemExit(
            f"this swap adds/removes control-based card(s) {'; '.join(desc(n) for n in ctrl)}; a goldfish-only "
            f"verdict is not valid (USER Q11). Mark the deck \"control_score\": true in {marker} and give it "
            "control-mode suite rows, then re-run. If the classification is wrong, correct the card's "
            "\"control_kind\" in cards.json.")
    if case == "control_only":
        raise SystemExit(
            f"control card in the swap: {'; '.join(desc(n) for n in ctrl)} -> control mode decides; goldfish not "
            "run.\n  The control-scored screen route is not built into deck_compare.py yet: score each arm with "
            "scripts/control_replay.py (games make / schedule / plan / make / ingest / assemble / report).")
    if case == "goldfish_with_check" and verbose:
        print("  NOTE: the control sanity check (default 200 control games, both arms on the same games; a delta "
              "beyond 2 se of opposite sign is reported to the USER, never overriding) is not built into this "
              "driver yet: run it with scripts/control_replay.py.")
    return {"case": case, "control_cards": ctrl, "classes": classes, "modes": modes}


def gate(spec):
    """Pre-flight + the refusals it implies, honouring the spec's hatches. -> the pre-flight report.

    `allow_card_gaps` waives the GAP refusal only. An unimplemented card is not waivable: the batch
    cannot run at all without it, so there is nothing to trade off. The control-scoring guard has NO
    hatch (S4)."""
    pf = preflight(spec)
    pf["control"] = control_guard(spec)
    refuse_on_cards({**pf, "gaps": []} if spec.raw.get("allow_card_gaps") else pf)
    report_gaps(spec)
    return pf


def pool_profile(spec, unscored):
    """Give the introduced cards a card_scores entry, so the screen does not mark an arm down for
    playing a card the profile has never heard of.

    ComputeHandScore (AIEngine.cpp) SKIPS a name that is not in card_scores, and the keep gate then
    compares that short sum against hand_score_threshold. So an unscored card is not scored neutrally
    -- it is scored as if the slot were empty, in the one arm that plays it. Same for the bottoming
    pick, where CardScore() returns 0.0 and the new card is bottomed first.

    The fix is one analyzer run over the UNION of every arm's cards (the same fixed recipe that
    produced the shipped scores: default keep, no gate, vial_target_mv from the deck), merged into a
    COPY of the shipped profile -- adding only the entries it lacks. Merging rather than replacing is
    what keeps the base arm's play unchanged: the added names cannot appear in a base-arm hand, and
    the shipped threshold keeps the meaning it was fitted with.

    -> path of the merged profile (in a directory with NO keep sidecar, so nothing auto-attaches)."""
    d = os.path.join(spec.out, "pool")
    gen = os.path.join(d, "gen")
    os.makedirs(gen, exist_ok=True)
    union = {n: max(a.get(n, 0) for a in spec.arms.values())
             for n in {c for a in spec.arms.values() for c in a}}
    ordered  = [(union[n], n) for _, n in spec.deck if union.get(n)]
    ordered += [(union[n], n) for n in sorted(set(union) - set(spec.counts))]
    out = os.path.join(d, spec.name + ".profile.json")
    # Reuse is keyed on the union AND on the profile being merged into, not on the file existing:
    # editing a combination or regenerating the deck's profile must not silently reuse the old merge.
    fp   = os.path.join(d, ".pool." + spec.name + ".json")   # per-stem: two decks share this dir
    want = json.dumps({"union": union, "src": open(spec.profile).read()}, sort_keys=True)
    if os.path.exists(out) and os.path.exists(fp) and open(fp).read() == want:
        print(f"  reusing pooled card scores: {os.path.relpath(out, ROOT)}")
        return out

    deck = os.path.join(gen, spec.name + ".txt")
    open(deck, "w").write(decklist_body(ordered, spec.side))
    log = os.path.join(spec.out, "poolgen.log")
    print(f"  deriving card scores for {', '.join(unscored)} over the {sum(union.values())}-card union"
          f"\n  (one mtg-analyze run, log {os.path.relpath(log, ROOT)})")
    with open(log, "w") as f:
        res = subprocess.run([engine_bin("mtg-analyze"), deck,
                              "--cards-json", CARDS_JSON,
                              "--seed", str(spec.raw.get("pool_seed", 66000001))],
                             stdout=subprocess.PIPE, stderr=f, text=True, cwd=ROOT,
                             # The union deck is still the BASE deck's modification context: pin its
                             # provider so the derived scores describe play under the deck's own
                             # heuristics (detection on the union would normally agree -- it holds
                             # every base card -- but agreement is not a guarantee; the pin is).
                             env={**os.environ,
                                  "MTG_PROVIDER_DECK": os.path.abspath(spec.base_path)})
    if res.returncode != 0:
        raise SystemExit(f"mtg-analyze exited {res.returncode}; see {log}")
    scores = json.loads(res.stdout).get("card_scores") or {}
    prof = json.load(open(spec.profile))
    merged = dict(prof.get("card_scores") or {})
    for n in unscored:
        if n not in scores:
            raise SystemExit(f"the analyzer returned no card score for {n} -- refusing to screen it "
                             "with an implicit 0")
        merged[n] = scores[n]
    prof["card_scores"] = merged
    json.dump(prof, open(out, "w"), indent=1)
    open(fp, "w").write(want)
    for n in unscored:
        print(f"    {n:24s} {[round(x, 4) for x in merged[n]]}")
    return out


def union_counts(spec):
    """The POOL: every card any arm plays, at the highest count any arm plays it.

    This is the deck the shared apparatus should be generated for, and the reason is structural, not
    a heuristic. Coverage is total BY CONSTRUCTION: every arm's cards are present (so nothing is
    unbucketed) and every bucket's union count is >= that bucket's count in any arm (so `EnumComps`'
    cap is never binding for an arm) -- the two ways `Decide` can answer present=false, both closed.
    No drop, no silent heuristic fallback, and above all no fall-back to lookahead bottoming."""
    return {n: max(a.get(n, 0) for a in spec.arms.values())
            for n in {c for a in spec.arms.values() for c in a}}


def pool_table(spec, why, dry=False):
    """Generate the pool's own exhaustive keep table, once, for the union deck. -> table path.

    A screening apparatus, NOT a shippable one. It is generated at `pool_R` (default 10), and an R=10
    table is measured to play ~0.032t weaker than a shipped R=60 one -- but SYMMETRICALLY, on every
    arm, where the own/foreign fit difference among R=10 tables is only 0.004t. Against the
    alternative it replaces (no table at all) it is better on both axes that matter: ~0.063t weaker
    play becomes ~0.032t, and ~22x per-game wall becomes ~1x. Adoption still goes through
    mulligan-profile.md; this never becomes a deck's sidecar."""
    d = os.path.join(spec.out, "pooltable")
    os.makedirs(d, exist_ok=True)
    R = int(spec.raw.get("pool_R", 10))
    counts = union_counts(spec)
    out = os.path.join(d, spec.name + ".keepmodel.exhaustive.profile.json")
    fp   = os.path.join(d, ".pooltable." + spec.name + ".json")
    want = json.dumps({"union": counts, "R": R}, sort_keys=True)
    if os.path.exists(out) and os.path.exists(fp) and open(fp).read() == want:
        print(f"  keep table     reusing the pool table: {os.path.relpath(out, ROOT)}")
        return out
    if dry:
        print(f"  keep table     WOULD generate a POOL table (R={R}) over the "
              f"{sum(counts.values())}-card union -> {os.path.relpath(out, ROOT)}")
        return out
    for stale in (out, out.replace(".profile.json", ".raw.json"),
                  os.path.join(d, spec.name + ".keepmodel.gencache.json")):
        if os.path.exists(stale):
            os.remove(stale)
    # The play profile and value sidecar go in FIRST: RunExhaustiveKeepMode resolves both
    # directory-relative off the decklist and now REFUSES without the profile (85e09b5).
    for src in (spec.profile, spec.value_profile, spec.bucket_policy):
        if src and os.path.exists(src):
            subprocess.check_call(["cp", "-f", src, d])
    ordered  = [(counts[n], n) for _, n in spec.deck if counts.get(n)]
    ordered += [(counts[n], n) for n in sorted(set(counts) - set(spec.counts))]
    deck = os.path.join(d, spec.deck_stem)   # <name>.txt -- NOT the per-run stem; see deck_stem
    open(deck, "w").write(decklist_body(ordered, spec.side))
    log = os.path.join(spec.out, "pooltable.log")
    print(f"  keep table     {why}\n"
          f"                 generating a POOL table (R={R}) over the {sum(counts.values())}-card union"
          f" -> {os.path.relpath(out, ROOT)}\n"
          f"                 (one-time per pool; log {os.path.relpath(log, ROOT)})")
    with open(log, "w") as f:
        subprocess.check_call([engine_bin("mtg-analyze"), deck,
                               "--seed", str(spec.raw.get("pool_table_seed", 55000001))],
                              stdout=f, stderr=subprocess.STDOUT, cwd=ROOT,
                              # Gen ROLLOUTS play games too: without the pin a union whose edit
                              # crossed a signature would fit the table under another archetype's
                              # heuristics -- the same class of silent apparatus swap as profile-less
                              # gen, one layer up.
                              env={**os.environ, "MTG_KEEP_EXHAUSTIVE": "1",
                                   "MTG_KEEP_ROLLOUTS": str(R),
                                   "MTG_PROVIDER_DECK": os.path.abspath(spec.base_path)})
    open(fp, "w").write(want)
    return out


def verify_bottoming(table_path, label):
    """"Never fall back to lookahead bottoming" is a property of the ARTIFACT, so assert it on the
    artifact. `Decide` covering a hand is not enough: `DecideBottom` independently returns false when
    the table has no bottoming block, when the flag is off, or when an entry carries no target row --
    and each of those silently restores the rollout-per-candidate path (~22x, and the clairvoyance-
    adjacent policy the tables exist to replace)."""
    op = gzip.open if table_path.endswith(".gz") else open
    ek = json.load(op(table_path, "rt")).get("exhaustive_keep") or {}
    K, entries = len(ek.get("buckets") or []), (ek.get("entries") or [])
    missing = sum(1 for e in entries
                  if not e.get("bottom_keep") or any(len(r) != K for r in e["bottom_keep"]))
    if not ek.get("bottoming_enabled") or not entries or missing:
        raise SystemExit(
            f"{label} cannot bottom every hand -- refusing.\n"
            f"  bottoming_enabled={ek.get('bottoming_enabled')}  entries={len(entries)}  "
            f"without a usable bottom row={missing}\n"
            "  Those hands would silently use lookahead bottoming instead.")


def verify_coverage(buckets, gen_counts, spec, label):
    """Refuse to run unless EVERY arm is fully answered by the table. The whole point of generating
    the pool table is that no arm silently degrades, so an unverified claim of coverage would put us
    back where we started -- this is an assertion, not a report."""
    names = {n for b in buckets for n in b}
    for tag, counts in spec.arms.items():
        miss = sorted(set(counts) - names)
        rate, over = fallback_rate(buckets, gen_counts, counts)
        if miss or rate:
            raise SystemExit(
                f"{label} does not cover arm '{tag}' -- refusing.\n"
                + (f"  unbucketed: {', '.join(miss)}\n" if miss else "")
                + (f"  {pct(rate)} of hands hit an unenumerated composition: {'; '.join(over)}\n"
                   if rate else "")
                + "  Every uncovered hand falls silently to the generic heuristic AND to lookahead\n"
                  "  bottoming, on this arm alone. Report this as a bug in the pool-table route.")


def screen(spec, dry_run, only=None, seed=None, label="screen", with_floor=None):
    """Every combination vs base, one shared apparatus, one pooled batch.

    `only` restricts which arms RUN without restricting which arms the apparatus is built from: a
    held-out confirmation has to reuse the multi-arm screen's exact apparatus, or a change in the
    number would conflate selection bias with an apparatus change."""
    os.makedirs(spec.out, exist_ok=True)
    pf = gate(spec)
    tpath, ek = table_meta(spec.profile)
    if ek is not None:
        verify_table_for_deck(ek, spec.counts, "the shipped keep table", tpath)
    bkts = None if ek is None else ek["buckets"]
    tbl = None if bkts is None else {n for b in bkts for n in b}
    if spec.arm_alias and bkts is None:
        raise SystemExit("\"arm_alias\" needs a shipped keep table to alias into")
    if spec.arm_alias and with_floor:
        raise SystemExit("\"arm_alias\" and --with-floor do not combine: the bracket builds its own "
                         "per-arm tables, which is generation (the alias route exists to avoid it)")
    if spec.arm_alias and spec.index_carry:
        raise SystemExit("\"arm_alias\" and index_carry do not combine (an aliased arm plays under its "
                         "own table, so the base cell's masks do not describe it)")

    def arm_buckets(tag):
        """The buckets this arm plays under: the shipped ones, plus its alias map's new names."""
        m = spec.arm_alias.get(tag) or {}
        if not m:
            return bkts
        out = [list(b) for b in bkts]
        for new, host in m.items():
            hit = [i for i, b in enumerate(out) if host in b]
            if not hit:
                raise SystemExit(f"\"arm_alias\" {tag}: host {host} is in no bucket of the table")
            out[hit[0]] = sorted(out[hit[0]] + [new])
        return out

    # An introduced card is covered for an arm when that arm's own (aliased) buckets hold it.
    uncovered = (sorted({c for t, a in spec.arms.items() for c in a
                         if c not in {n for b in arm_buckets(t) for n in b}})
                 if tbl is not None else [])
    # Composition coverage, the second cliff (see fallback_rate). Only meaningful once every card is
    # bucketed -- an unbucketed card already drops the table below.
    fb = ({t: fallback_rate(arm_buckets(t), spec.counts, c) for t, c in spec.arms.items()}
          if tbl is not None and not uncovered else {})
    worst = max((r for r, _ in fb.values()), default=0.0)
    # The threshold is a bias budget, not a taste: a table is worth ~0.063t (measured), so a
    # one-sided fall-through rate p costs about p*0.063t. At 1% that is 0.0006t -- a tenth of the
    # measured apparatus floor (0.0068-0.0079). Dropping the table instead is NOT free: it costs
    # ~0.063t of play quality on BOTH arms and ~22x per-game wall, so trading it away for a 0.008%
    # fall-through would be absurd. "max_fallback" overrides; 0 forces the old all-or-nothing rule.
    max_fb = spec.raw.get("max_fallback", 0.01)
    use_table = tbl is not None and not uncovered and worst <= max_fb

    print(f"base: {spec.raw['base']}  ({sum(spec.counts.values())} cards)")
    for tag, counts in spec.arms.items():
        if tag == "base":
            continue
        d = sorted(set(counts) | set(spec.counts))
        ch = [f"{n} {spec.counts.get(n,0)}->{counts.get(n,0)}" for n in d
              if counts.get(n, 0) != spec.counts.get(n, 0)]
        tot, b = sum(counts.values()), sum(spec.counts.values())
        # A size change is legal (survivors keep their relative order, so alignment degrades
        # gracefully) but is nearly always a typo in the spec -- say so rather than let it pass.
        warn = "" if tot == b else f"  <-- SIZE {b}->{tot}, intended?"
        print(f"  {tag:22s} {tot:3d} cards  |  " + ", ".join(ch) + warn)
    report_slot_alignment(spec)
    print("\napparatus:")
    print(f"  play profile   {os.path.relpath(spec.profile, ROOT) if spec.profile else 'NONE (deliberate)'}")
    print(f"  play settings  d{spec.depth} / {spec.budget}ms   <- {spec.play_source}")
    # Print the format block whenever the format is not simply the default: either several of them, or
    # a single spec-level override. `any(spec.formats)` is NOT the test -- the sole unnamed format is
    # the empty-string key, which is falsey even when it carries starting_life=30.
    if len(spec.formats) > 1 or spec.starting_life is not None or spec.opponent_heads is not None:
        if len(spec.formats) > 1:
            print(f"  FORMATS        {len(spec.formats)}, every combination run under each and compared"
                  f" to ITS OWN base")
            for lbl, f in spec.formats.items():
                print(f"                   {lbl:12s} starting_life={f.get('starting_life', 20)}"
                      f" opponent_heads={f.get('opponent_heads', 1)}")
        else:
            print(f"  FORMAT         starting_life={spec.starting_life} opponent_heads={spec.opponent_heads}"
                  f"  (identical on every arm)")
        print( "                 NOTE: the keep table and value leaf below were fitted at the deck's"
               " OWN format.\n"
               "                 Symmetric across arms, so the DELTA holds; the absolute level is NOT"
               " comparable\n"
               "                 to a single-opponent screen, and card thresholds keyed on a life"
               " total (Serra\n"
               "                 Ascendant's 30) can change state entirely.")
        if len(spec.formats) > 1:
            print("                 So compare DELTAS across the formats below, never LEVELS: a base"
                  " at a higher\n"
                  "                 starting life is slower for a reason that has nothing to do with"
                  " any card under\n"
                  "                 test. (Note what `opponent_heads` does and does not do -- both"
                  " heads share ONE\n"
                  "                 life pool (core/GameSetup.h), so it changes TARGETING and 'each"
                  " opponent'\n"
                  "                 arithmetic, never the amount of damage needed.)")
    print(f"  value model    {os.path.relpath(spec.value_profile, ROOT) if spec.value_profile else 'none'}"
          + ("" if not spec.value_profile else
             "  (LEGACY ladder rig: attached but never decides -- plays 0.079t below shipped)"
             if spec.ladder_rig else "  (DECIDES, as shipped play does)"))
    # The apparatus is never silently downgraded. If the shipped table cannot answer every arm, the
    # pool gets its OWN table over the union deck rather than every arm losing the table -- dropping
    # it costs ~0.063t of play quality on both arms, ~22x per-game wall, AND regresses bottoming to
    # the clairvoyance-adjacent lookahead the tables exist to replace (every shipped sidecar has
    # bottoming_enabled). "pool_table": false restores the old symmetric-drop behaviour.
    gen_counts, table_src = spec.counts, None
    if tbl is None:
        print("  keep table     none found -> heuristic mulligan on every arm (symmetric)")
    elif (uncovered or not use_table) and spec.raw.get("pool_table") is not False:
        why = (f"the shipped table does not bucket {', '.join(uncovered)}" if uncovered else
               f"{pct(worst)} of hands would hit a composition it never enumerated "
               f"(limit {max_fb*100:.2f}%)")
        table_src = pool_table(spec, why, dry=dry_run)
        _, pool_ek = table_meta(table_src)
        gen_counts = union_counts(spec)
        if pool_ek is not None:
            bkts = pool_ek["buckets"]
            verify_coverage(bkts, gen_counts, spec, "the pool table")
            verify_bottoming(table_src, "the pool table")
            verify_table_for_deck(pool_ek, gen_counts, "the pool table", table_src)
            print(f"                 {describe_table(table_src, pool_ek)}")
            print("                 verified: every arm fully covered (no heuristic keep, no lookahead"
                  " bottoming)")
        elif not dry_run:
            raise SystemExit(f"the pool table was not produced: {table_src}")
        # The union spans EVERY arm of this spec, so the apparatus is a property of the whole spec
        # rather than of any one comparison. Worth saying out loud: adding or removing a combination
        # regenerates it (the fingerprint is the union + R), which silently changes the apparatus the
        # other arms were measured under -- so numbers do not carry across spec edits.
        print(f"                 NOTE the union spans all {len(spec.arms)} arms of this spec; adding or"
              " removing one\n                 rebuilds it, so these numbers do not carry across spec"
              " edits")
        use_table = True
    elif uncovered:
        print(f"  keep table     DROPPED from every arm -- not bucketed: {', '.join(uncovered)}")
        print("                 (\"pool_table\": false -- symmetric, but both arms lose the table AND")
        print("                  its bottoming. The PLAY profile above stays attached.)")
    elif not use_table:
        print(f"  keep table     DROPPED from every arm -- {pct(worst)} composition fall-through"
              f" (limit {max_fb*100:.2f}%), \"pool_table\": false")
        for t, (r, over) in sorted(fb.items(), key=lambda kv: -kv[1][0]):
            if over:
                print(f"                   {t:20s} {pct(r):>9s}  " + "; ".join(over))
    else:
        print("  keep table     shared, on every arm (all cards covered)")
        print(f"                 {describe_table(tpath, ek)}")
        if worst > 0:
            print(f"                 composition fall-through {pct(worst)} worst-arm "
                  f"(<= {max_fb*100:.2f}% limit, ~{worst*0.063:.5f}t of one-sided bias)")

    # An introduced card the profile cannot score is the one asymmetry left, and it points the wrong
    # way by construction -- against the arm that plays the new card. Fix it before running, never
    # after: the screen's number would look perfectly ordinary.
    profile = spec.profile
    if pf["unscored"]:
        if spec.raw.get("pool_profile") is False:
            print(f"  card scores    MISSING for {', '.join(pf['unscored'])} -- \"pool_profile\": false, so"
                  " the\n                 screen runs BIASED AGAINST the arms holding them")
        else:
            print(f"  card scores    absent for {', '.join(pf['unscored'])} -> pooling")
            profile = pool_profile(spec, pf["unscored"])
    elif spec.introduced:
        print("  card scores    the profile already scores every introduced card")

    # Pair whatever profile we ended up with against whatever table we ended up with. Needed whenever
    # the profile is no longer the deck's own file: the sidecar is presence-gated off the PROFILE's
    # directory+stem, so a pooled-card_scores profile sitting in a scratch dir would silently take
    # the table with it -- the same class of loss as the table-drop bug, one level down.
    if use_table and (table_src or profile is not spec.profile):
        profile = apparatus_dir(spec.out, "pool", spec.name, profile, table_src or shipped_table(spec.profile))

    # "arm_alias": each aliased arm gets the shipped table with its new names in their hosts' buckets,
    # beside a copy of the SAME play profile every other arm gets (pooled card scores included).
    arm_profiles, arm_tables = {}, {}
    if spec.arm_alias:
        if not use_table or table_src is not None:
            raise SystemExit("\"arm_alias\" needs the shipped table to be the shared apparatus (it was "
                             + ("dropped" if not use_table else "replaced by a pool table") + ")")
        src = shipped_table(spec.profile)
        adir = os.path.join(spec.out, "alias_tables")
        os.makedirs(adir, exist_ok=True)
        print("  arm alias      the introduced cards ride their hosts' buckets, per arm "
              "(K unchanged, nothing generated):")
        built = {}
        for tag in spec.arms:
            m = spec.arm_alias.get(tag)
            if not m:
                continue
            key = json.dumps(sorted(m.items()))
            if key not in built:
                h = hashlib.sha1(key.encode()).hexdigest()[:10]
                tpath_a = os.path.join(adir, f"{h}.keepmodel.exhaustive.profile.json.gz")
                want = arm_buckets(tag)
                have = None
                if os.path.exists(tpath_a):
                    try:
                        have = json.load(gzip.open(tpath_a, "rt"))["exhaustive_keep"]["buckets"]
                    except Exception:
                        have = None
                if have != want:
                    d = json.load(gzip.open(src, "rt"))
                    d["exhaustive_keep"]["buckets"] = want
                    tmp = tpath_a + ".tmp"
                    with gzip.open(tmp, "wt") as f:
                        json.dump(d, f)
                    os.replace(tmp, tpath_a)
                built[key] = apparatus_dir(spec.out, "alias_" + h, spec.name, profile, tpath_a)
                arm_tables[key] = tpath_a
            arm_profiles[tag] = built[key]
            print(f"                   {tag:20s} " + ", ".join(f"{n} -> [{h}]" for n, h in sorted(m.items()))
                  + f"   ({os.path.relpath(arm_tables[key], ROOT)})")

    # What the two blocks of a --confirm must agree on. Comparing a screen against a held-out block
    # is only meaningful if the APPARATUS was identical: same arms (the pool table is built from all
    # of them), same profile CONTENT, same table bytes, same play settings. Editing the spec between
    # the two runs would otherwise show up as "shrinkage" -- selection bias and an apparatus change
    # are indistinguishable in the number, so the driver records enough to tell them apart.
    def stamp(path):
        if not path or not os.path.exists(path):
            return None
        st_ = os.stat(path)
        return {"path": os.path.relpath(path, ROOT), "size": st_.st_size,
                "sha1": hashlib.sha1(open(path, "rb").read()).hexdigest()[:12]
                        if st_.st_size < 4 << 20 else None}

    run_arms = [t for t in spec.arms if only is None or t in only]
    jobs, decks = [], {}
    for tag in run_arms:
        # ONE decklist and ONE numbering per combination, shared by every format it runs under: the
        # format changes the game, never the cards, so a per-format decklist would be the same bytes
        # under a second name -- and two numbering.json files for one arm is the collision the
        # per-deck scratch directories exist to prevent.
        dp, np_ = spec.write_arm(tag, os.path.join(spec.out, tag))
        decks[tag] = (dp, np_)
        for fmt in spec.formats:
            j = spec.job(spec.jname(fmt, tag), dp, np_, arm_profiles.get(tag, profile), seed=seed,
                         fmt=fmt, tag=tag)
            # Driver-only, stripped before the manifest (see run_with_carry): the index carry has to
            # map a job name back to its ARM (which cards changed) and its FORMAT (whose base cell's
            # masks apply). Re-deriving either by parsing the job NAME would break the moment a tag
            # contained the format separator.
            j["__tag"], j["__fmt"] = tag, fmt
            jobs.append(j)
    # --with-floor: the bracket's SHARED cells are the screen's own arms, so run the bracket's own
    # cells in the SAME batch instead of re-running base and the variant in a second invocation. That
    # is not an approximation -- a separate --floor produced per-job digests identical to the screen's
    # for exactly these cells -- it is the same games, run once.
    ftags = [t.strip() for t in (with_floor or "").split(",") if t.strip()]
    bad = [t for t in ftags if t not in run_arms or t == "base"]
    if bad:
        raise SystemExit(f"--with-floor wants arms this screen runs: {', '.join(bad)} is not one")
    if ftags and spec.raw.get("formats"):
        # The bracket's cells are (deck x table) pairs named per ARM; under several formats each would
        # need a per-format cell AND a per-format reading of the nulls, and a floor measured at one
        # format does not bound the other's. Refuse rather than report a bracket that silently covers
        # one format's arms only.
        raise SystemExit("--with-floor does not span a multi-format spec: a bias floor is measured at "
                         "one format.\n  Split the format out into its own single-format spec to "
                         "bracket it.")
    fmeta = None
    if ftags:
        R = int(spec.raw.get("floor_R", 10))
        print(f"\n  bracketing {', '.join(ftags)} in the same batch:")
        route, own_tbl_f, own_app, per_arm, base_key = bracket_own_tables(spec, ftags, decks, R,
                                                                          profile, dry_run)
        bracket_tbl = {("own_" + k): v for k, v in own_tbl_f.items()}
        # A bracket cell whose table IS the screen's own table is the screen's ARM -- most often the
        # base deck's own cell when the edits drop a card and the brackets are reweighted, because
        # then "the base deck's own table" is the shipped one. Point at the arm instead of running an
        # identical 20,000-game cell under a second name.
        screen_tbl = os.path.realpath(table_src or tpath) if use_table and (table_src or tpath) else None
        cell_name, seen = {}, set()
        for t in ftags:
            for d, key in ((t, "own_" + t), ("base", base_key[t])):
                same = screen_tbl and os.path.realpath(bracket_tbl[key]) == screen_tbl
                cell_name[(d, key)] = d if same else f"{d}__{key}"
                if not same and (d, key) not in seen:
                    seen.add((d, key))
                    jobs.append(spec.job(f"{d}__{key}", decks[d][0], decks[d][1], own_app[key],
                                         seed=seed))
        fmeta = (ftags, route, per_arm, base_key, R, cell_name)
    # Only present when used, so a spec without aliases fingerprints exactly as before.
    alias_fp = ({"arm_alias": spec.arm_alias,
                 "arm_tables": {k: stamp(v) for k, v in arm_tables.items()}} if spec.arm_alias else {})
    # The pairing references, likewise only when declared. INFORMATIONAL for --confirm (like the
    # seed): a reference changes which card sits on which number, so which games are dealt, never
    # what any arm's expected result is.
    parent_fp = ({"parent": {t: r for t, r in spec.parent.items() if r != "base"}}
                 if any(r != "base" for r in spec.parent.values()) else {})
    json.dump({**alias_fp, **parent_fp, "arms": spec.arms, "arm_flags": spec.arm_flags,
               "games": spec.games, "depth": spec.depth,
               "budget_ms": spec.budget, "max_turns": spec.maxturn, "use_table": use_table,
               # Recorded but INFORMATIONAL (see confirm's `informational` set): it changes which
               # games ran, never what any of them played.
               "index_carry": spec.index_carry,
               # What actually decides play is the BINARY; the commit beside it is
               # metadata (two commits touching only this driver produce identical games,
               # and --confirm refused a comparison across exactly that pair).
               "engine_commit": head_commit(),
               "engine": stamp(engine_bin("mtg")),
               "profile": stamp(profile), "table": stamp(table_src or (tpath if use_table else None)),
               "value_profile": stamp(spec.value_profile),
               # The FORMAT is part of the apparatus: a --confirm whose held-out block ran at a
               # different starting_life / opponent_heads is not a held-out block, it is a different
               # game. Recorded here so the comparison is refused rather than silently reported as
               # shrinkage.
               "starting_life": spec.starting_life, "opponent_heads": spec.opponent_heads,
               "formats": spec.formats,
               "seed": spec.seed if seed is None else seed},
              open(os.path.join(spec.out, f"{spec.stem}.{label}.fingerprint.json"), "w"), indent=1)
    print(f"\n{len(jobs)} arms x {spec.games:,} games -> ONE pooled batch"
          + (f"   (seed {seed}, held out from the screen's {spec.seed})" if seed is not None else ""))
    if dry_run:
        # The manifest a real run would write: run_batch / run_with_carry strip the driver-only
        # `__tag` / `__fmt` keys before writing theirs, and this one used to keep them -- so a
        # --dry-run manifest could never be diffed byte-for-byte against the run it previews.
        json.dump({"jobs": [{k: v for k, v in j.items() if not k.startswith("__")} for j in jobs]},
                  open(os.path.join(spec.out, f"{spec.stem}.{label}.manifest.json"), "w"), indent=1)
        return 0

    # Drop the TABLE without dropping the PROFILE. Passing profile=None would do both -- the arm
    # decklists sit in a scratch directory, so BatchRunner's auto-detect finds nothing and falls back
    # to DefaultProfile() in silence. MTG_EXHAUSTIVE_PROFILE=none suppresses exactly the sidecar
    # (AttachExhaustiveSidecar), process-globally, which is what "symmetric" means here.
    env = {} if use_table else {"MTG_EXHAUSTIVE_PROFILE": "none"}
    carry_rep = None
    if spec.index_carry:
        ok, why = carry_sites_unchanged()
        if not ok:
            raise SystemExit(why)
        if ftags:
            # A bracket cell's whole point is that it plays under a DIFFERENT table, so base's masks
            # (recorded under the screen's table) do not describe it -- and the bracket also builds
            # per-deck tables, which is the thing the carry is meant to make unnecessary. Refuse
            # rather than carry the arms and quietly not the bracket.
            raise SystemExit("index_carry and --with-floor do not combine: a bracket cell plays "
                             "under its own table, so the base cell's masks do not describe it.\n"
                             "  Run the bracket as its own invocation with index_carry off.")
        got, carry_rep = run_with_carry(spec, jobs, env, label, decks, profile)
    else:
        got = score(run_batch([{k: v for k, v in j.items() if not k.startswith("__")} for j in jobs],
                              spec.out, f"{spec.stem}.{label}", spec.threads, env,
                              pin_deck=spec.base_path),
                    [j["name"] for j in jobs],
                    spec.maxturn, expect=spec.games)
    if carry_rep:
        report_carry(carry_rep, spec.games)
    common = sorted(set.intersection(*[set(v) for v in got.values()]))
    print(f"\n{len(common):,} paired games, d{spec.depth} budget {spec.budget}ms   (negative delta = FASTER)")
    cost = job_costs(os.path.join(spec.out, f"{spec.stem}.{label}.err"))
    if spec.index_carry:
        # The base cell ran in WAVE 1 and so logged its per-job cost to a different file. Without
        # this the ms/game column reads `nan` for base -- and for every carried arm, because the
        # table normalises against base -- which is the one column that would make a reader think
        # the carry had broken the run. (It also makes the carried arms' ms/game a genuine
        # like-for-like: the number is per PLAYED game in both waves.)
        cost.update(job_costs(os.path.join(spec.out, f"{spec.stem}.{label}.carrybase.err")))
    cost = {k: v for k, v in cost.items() if k in {j["name"] for j in jobs}}
    others = [t for t in run_arms if t != "base"]
    results = {}
    for fmt in spec.formats:
        jn = lambda t: spec.jname(fmt, t)
        if len(spec.formats) > 1:
            f = spec.formats[fmt]
            print(f"\n=== {fmt}  (starting_life={f.get('starting_life', 20)},"
                  f" opponent_heads={f.get('opponent_heads', 1)}) ===")
        print()
        print(f"  {'combination':22s} {'avg':>8s} {'delta':>9s} {'se':>8s} {'t':>7s} {'ident':>7s} "
              f"{'n@3sig/0.03t':>13s} {'ms/game':>9s}")
        print(f"  {'base':22s} {st.mean([got[jn('base')][g] for g in common]):8.4f}"
              + " " * 49 + f"{cost.get(jn('base'), float('nan')):9.1f}")
        res = results[fmt] = {}
        for tag in others:
            d, se, n, ident = paired(got, jn("base"), jn(tag))
            need = 9 * (se * math.sqrt(n)) ** 2 / 0.03 ** 2
            res[tag] = {"delta": d, "se": se, "n": n, "identical_pct": ident,
                        "avg": st.mean([got[jn(tag)][g] for g in common]),
                        "ms_per_game": cost.get(jn(tag))}
            print(f"  {tag:22s} {st.mean([got[jn(tag)][g] for g in common]):8.4f} {d:+9.4f} {se:8.4f} "
                  f"{d/se if se else float('nan'):+7.2f} {ident:6.1f}% {need:13,.0f} "
                  f"{cost.get(jn(tag), float('nan')):9.1f}")

        # The apparatus's ROLLOUT half, reported beside the result rather than left to a later audit.
        # Reweighting bounds the weighting half at ~0.001t; what stayed unbounded is that the shared
        # table's cell values were fit to the BASE deck's library. Printed as the scatter d* that would
        # be needed to fake each effect, because that is directly comparable to a measured scatter.
        raw_p = raw_sidecar(spec.profile)
        if use_table and raw_p and not raw_profile_mismatch(spec.profile) \
                and spec.raw.get("misfit_bound", True) and res:
            try:
                _, ek_m = table_meta(shipped_table(spec.profile))
                rows = []
                for tag, r in res.items():
                    cnt, dsz = __import__("keep_margin").deck_counts(decks[tag][0], ek_m["buckets"])
                    rows.append((tag, r["delta"], misfit_delta_star(raw_p, cnt, dsz, r["delta"])))
            except Exception as e:                        # never let an audit line kill a measurement
                print(f"\n  apparatus bound unavailable ({e})")
                rows = []
            if rows:
                print(f"\n  apparatus (rollout half): the cell-value SCATTER that could fake each effect")
                for tag, d, ds in rows:
                    if ds is None:
                        print(f"    {tag:20s} delta {d:+.4f}   d* > {MISFIT_GRID[-1]:.2f}t "
                              f"(off the grid -- misfit cannot reach this effect)")
                    else:
                        print(f"    {tag:20s} delta {d:+.4f}   d* = {ds:.3f}t")
                print("    Compare d* against a MEASURED scatter: scripts/keep_delta.py --arm ... "
                      "(burn's\n    Skullcrack->Bolt measured 0.054t). d* far above it => the effect is"
                      " not apparatus.\n    Sign is one-way too: misfit falls on the arm alone, so it"
                      " can only make an edit look SLOWER.")
        # Ranking is what a multi-arm spec is FOR, and every arm was measured against base rather than
        # against each other -- so the interesting comparison (the top two) was the one not printed.
        # The data is already there and paired on the same game indices; only the subtraction was
        # missing.
        if len(others) > 1:
            rank = sorted(others, key=lambda t: res[t]["delta"])
            print(f"\n  ranked, and each pair compared directly (negative = the ROW is faster):\n")
            print("  " + " " * 22 + "".join(f"{t:>12.12s}" for t in rank))
            for a in rank:
                row = "".join(f"{'--':>12s}" if a == b else f"{paired(got, jn(b), jn(a))[0]:+12.4f}"
                              for b in rank)
                print(f"  {a:22s}{row}")
            top, second = rank[0], rank[1]
            d, se, _, _ = paired(got, jn(second), jn(top))
            print(f"\n  best two: {top} vs {second} = {d:+.4f} +-{se:.4f} "
                  f"(t = {d/se if se else float('nan'):+.2f})")

    # ms/game is a SUM OF PER-GAME WALL TIMES, so it inflates when the box is busy -- including with
    # this run's own other arms. It is a sizing aid, not a benchmark; say so where it is printed.
    # It is also ORDER-BIASED: each arm is one job, the pool runs a cost tier's jobs in job order, so
    # the last arm's games run in the draining tail and read faster (2026-11-19: the same deterministic
    # game measured 11-30 s by when it ran). A wall A/B goes through an arms-innermost, order-rotated
    # manifest and scripts/ab_wall.py, never through this column.
    if cost and max(cost.values()) > 2 * min(cost.values()):
        hi, lo = max(cost, key=cost.get), min(cost, key=cost.get)
        print(f"\n  cost is NOT uniform across arms: {hi} is {cost[hi]/cost[lo]:.1f}x {lo} per game"
              f" ({cost[hi]:.0f} vs {cost[lo]:.0f} ms).\n  A screen's wall clock is set by its"
              " priciest arm; ms/game is wall, so it inflates under load and favours later arms"
              " (not a wall A/B: see scripts/ab_wall.py).")

    # THE CROSS-FORMAT COMPARISON, which is the whole reason the axis is per-arm. It is a
    # difference-of-differences, and it is PAIRED: a game index carries the same seed and the same
    # `deck_numbering` in both formats, so the two worlds open on the SAME seven cards and diverge only
    # because the format did. Pairing it is therefore not an approximation, and it removes the opening-
    # hand variance that dominates an unpaired comparison of two 20,000-game blocks.
    #
    #   D_g = [arm(f2)_g - base(f2)_g] - [arm(f1)_g - base(f1)_g]
    #
    # Negative = the combination is worth MORE in f2 than in f1. The LEVELS are not comparable across
    # formats (a 2HG base is slower because it must deal 60 damage across two heads) but this
    # difference is, because each format's base is subtracted off inside its own world.
    if len(spec.formats) > 1 and others:
        fl = list(spec.formats)
        print(f"\n  SAME combination, the two formats compared (difference-of-differences, paired on"
              f" the\n  game index -- both formats open on the same hand). Negative = worth MORE in"
              f" the later format:\n")
        print(f"  {'combination':22s}" + "".join(f"{f:>11.11s}" for f in fl)
              + f"{'  ' + fl[-1] + '-' + fl[0]:>16.16s} {'se':>8s} {'t':>7s}")
        for tag in others:
            ds = [results[f][tag]["delta"] for f in fl]
            D = [(got[spec.jname(fl[-1], tag)][g] - got[spec.jname(fl[-1], "base")][g])
                 - (got[spec.jname(fl[0], tag)][g] - got[spec.jname(fl[0], "base")][g])
                 for g in common]
            gap = st.mean(D)
            se_g = st.pstdev(D) / math.sqrt(len(D)) if D else float("nan")
            print(f"  {tag:22s}" + "".join(f"{d:+11.4f}" for d in ds)
                  + f"{gap:+16.4f} {se_g:8.4f} {gap/se_g if se_g else float('nan'):+7.2f}")
        print("\n  A sign flip in this column is a real deckbuilding fact, not noise to average away:"
              "\n  the two formats want different cards. Report BOTH, and say which one a list is for.")
    # results.json keeps its historical FLAT shape for a single-format spec (`results[tag]`), and goes
    # one level deeper only when there is more than one format to keep apart (`results[fmt][tag]`).
    single = list(spec.formats)[0] if len(spec.formats) == 1 else None
    results_out = results[single] if single is not None else results
    base_avg = {f: st.mean([got[spec.jname(f, "base")][g] for g in common]) for f in spec.formats}
    # Selecting the max over N arms on ONE seed block is optimistic even when every individual delta
    # is honest -- the winner is the arm whose noise pointed the right way. `--confirm` re-runs it on
    # disjoint seeds, which is the same train/held-out discipline
    # .claude/skills/heuristic-optimization.md applies to a swept heuristic. Under several formats the
    # winner is picked per format, and they need not be the same arm -- which is itself a result.
    if len(others) > 1:
        wins = {f: min(others, key=lambda t: results[f][t]["delta"]) for f in spec.formats}
        for f, w in wins.items():
            print(f"\n  the winner of a {len(others)}-combination screen is selection-biased"
                  + (f" ({f}: {w})" if f else f": {w}") + "; confirm on disjoint seeds with"
                  f"\n    python3 scripts/deck_compare.py <spec> --confirm {w}")
    # Results have been stdout-only, so nothing accumulated and nothing could be re-read: the
    # "numbers do not carry across spec edits" hazard stayed a warning instead of a check. This is the
    # same object the fingerprint describes, with the measurements attached.
    json.dump({"spec": os.path.relpath(spec.raw_path, ROOT), "label": label,
               "engine_commit": head_commit(), "seed": spec.seed if seed is None else seed,
               "games": spec.games, "n_paired": len(common),
               "base_avg": base_avg[single] if single is not None else base_avg,
               "formats": spec.formats, "results": results_out},
              open(os.path.join(spec.out, f"{spec.stem}.{label}.results.json"), "w"), indent=1)
    if fmeta:
        ftags, route, per_arm, base_key, R, cell_name = fmeta
        for tag in ftags:
            rw = route[tag] == "reweight"
            own_R = (table_meta(spec.profile)[1] or {}).get("effective_R", "?") if rw else R
            report_bracket(spec, got, tag,
                           {"bs": "base", "vs": tag,
                            "bo": cell_name[("base", base_key[tag])],
                            "vo": cell_name[(tag, "own_" + tag)]},
                           R, rw, own_R, per_arm[tag], table_src is not None)
    if label == "screen":
        print("\nNOTE: this is a SCREEN. Every arm shares one apparatus, so the measured delta carries an")
        print("apparatus bias floor. `--floor <tag>` MEASURES that floor for one combination instead of")
        print("assuming it; do that for any result whose margin over the floor is not several-fold.")
    return 0


def apparatus_dir(out, name, stem, profile_src, table_src):
    """A directory the engine will resolve ONE chosen keep table out of.

    The sidecar is presence-gated off the PROFILE path's directory+stem
    (`AttachExhaustiveSidecar`, MulliganProfileIO.h), so pairing an arbitrary table with the deck's
    real play profile is just a directory holding both under the deck's stem. That keeps the play
    profile attached -- which is the whole point: a run without it plays a deck we do not ship."""
    d = os.path.join(out, "app_" + name)
    os.makedirs(d, exist_ok=True)
    prof = os.path.join(d, stem + ".profile.json")
    subprocess.check_call(["cp", "-f", profile_src, prof])
    # Clear BOTH names the engine would resolve, not just the one we are about to write.
    # AttachExhaustiveSidecar (MulliganProfileIO.h) tries ".gz" FIRST and falls back to the plain
    # .json, so a directory reused across runs -- app_ship/ is reused by every --floor on a deck --
    # keeps whichever it was given first and silently outranks the new link. It cost a real
    # measurement: a --floor whose shared apparatus was a pool table (plain .json) actually ran under
    # a `.gz` shipped table left behind by an earlier run, and reported that table's numbers under the
    # pool table's label, with the coverage print (computed from the INTENDED table) saying "full".
    # No parsed-table cache to carry along any more: the engine's on-disk keep table (ai/KeepTable.h)
    # is keyed by the sidecar's CANONICAL path, so a symlink here shares the real table's cache by
    # itself. A `.bincache` link left by an older version of this script is removed as dead weight.
    for e in (".keepmodel.exhaustive.profile.json.gz", ".keepmodel.exhaustive.profile.json"):
        p = os.path.join(d, stem + e)
        if os.path.lexists(p):
            os.remove(p)
        if os.path.islink(p + ".bincache"):
            os.remove(p + ".bincache")
    ext = ".keepmodel.exhaustive.profile.json" + (".gz" if table_src.endswith(".gz") else "")
    link = os.path.join(d, stem + ext)
    os.symlink(os.path.abspath(table_src), link)
    return prof


def raw_sidecar(profile_path):
    """The committed RAW sidecar beside a deck's profile, or None. Every deck that ships a keep table
    ships its raw too (per-deck-folder-layout.md), gzipped."""
    stem = re.sub(r"\.profile\.json$", "", profile_path or "")
    for ext in (".keepmodel.exhaustive.raw.json.gz", ".keepmodel.exhaustive.raw.json"):
        if stem and os.path.exists(stem + ext):
            return stem + ext
    return None


# Log-spaced so ONE pass over the decision surface yields the whole curve; inverting it by binary
# search would cost a pass per probe (a minute each on Goblins' 417k cells).
MISFIT_GRID = tuple(round(0.002 * 1.3 ** i, 6) for i in range(24))


def misfit_delta_star(raw_path, counts, deck_size, effect):
    """The cell-value SCATTER at which the shared table's rollout-half misfit could account for an
    effect of this size -- i.e. how wrong the apparatus would have to be to have invented the result.

    Reweighting reproduces the table's WEIGHTING half exactly, so what is left unbounded is that its
    cell values were estimated on the base deck's library. A misfit cell only costs anything if it
    flips a decision, and the cost of a flip is that decision's distance to its threshold, so the bias
    is bounded by SUM w*|margin| over decisions within `d` of flipping (scripts/keep_margin.py).
    Inverting that bound against the measured effect is the form a reader can act on: compare `d*` to
    a measured scatter (scripts/keep_delta.py; burn's Skullcrack->Bolt came out at 0.054t)."""
    import keep_margin                                   # deferred: a pass costs ~1s..1min by deck
    curve = keep_margin.bound_for(raw_path, counts, deck_size, deltas=MISFIT_GRID)
    prev_d = prev_b = 0.0
    for d in sorted(curve):
        b = curve[d]
        if b >= abs(effect):
            if b == prev_b:
                return d
            return prev_d + (d - prev_d) * (abs(effect) - prev_b) / (b - prev_b)
        prev_d, prev_b = d, b
    return None                                          # bound never reaches the effect on this grid


def raw_profile_mismatch(profile_path):
    """'' if the deck's committed raw sidecar actually rebuilds its committed keep table, else why not.

    A raw generated at a different max_mull (or missing the hand-size tables the profile's deeper
    mulligans read) builds a DIFFERENT policy. `scripts/keep_margin.py` carries the same check."""
    raw_p, tbl_p = raw_sidecar(profile_path), shipped_table(profile_path)
    if not (raw_p and tbl_p):
        return ""
    try:
        op = gzip.open if raw_p.endswith(".gz") else open
        raw = json.load(op(raw_p, "rt"))
        _, ek = table_meta(tbl_p)
    except Exception as e:                                   # unreadable -> let the caller's own path report
        return f"unreadable ({e})"
    pm, rm = ek.get("max_mull"), raw.get("meta", {}).get("max_mull")
    have = {s["H"] for s in raw.get("sizes", [])}
    need = {7 - m for m in range(int(pm or 0) + 1)}
    if rm != pm:
        return f"max_mull raw={rm} profile={pm}"
    if need - have:
        return f"raw lacks hand sizes {sorted(need - have)}"
    if raw.get("buckets") != ek.get("buckets"):
        return "bucketing differs"
    return ""


def reweight_ok(spec, tag):
    """Can an existing base-deck table be retargeted to this combination with ZERO rollouts?

    Only if every hand the arm can draw is a cell the source table already holds. `BuildPolicyFromTables`
    takes `count` separately from the rollout values and recomputes `HandWeights` from it, so a
    different count vector is just a re-weighting -- but a bucket RAISED above its base cap makes
    compositions reachable that were never enumerated, and those cells do not exist to be reweighted.
    That is exactly the condition `fallback_rate` already measures, so reuse it rather than re-derive.

    Introduced cards are out: a card the base table never bucketed has no cells at all."""
    if set(spec.arms[tag]) - set(spec.counts):
        return False, "it introduces a card the source table never bucketed"
    bk = table_buckets(spec.profile)
    if not bk:
        return False, "the deck ships no keep table to retarget"
    # The gate reads the PROFILE's buckets but the reweight rebuilds from the RAW, and nothing
    # required the two to be the same generation. Anti-Lifegain ships a max_mull=3 raw (sizes 7-4
    # only) beside a max_mull=6 profile, so a reweight there would quietly hand the arm a shallower
    # mulligan policy than the base plays -- an asymmetry in the apparatus, which is the one thing
    # screening may not have.
    bad = raw_profile_mismatch(spec.profile)
    if bad:
        return False, f"its committed raw does not build its committed profile ({bad})"
    rate, over = fallback_rate(bk, spec.counts, spec.arms[tag])
    # Gate on the SAME bias budget the screen uses, not on exactly zero. A raised bucket leaves some
    # hands with no cell to reweight, and those fall through -- but so does the screen's own shared
    # table above `max_fallback`, and at 0.0004% (a 4-of raised to a 5-of) that is ~0.0000003t of
    # one-sided bias. Refusing it forced the alternative: a ~20-minute generated bracket whose floor
    # is dominated by its own generation noise (~0.0075 measured on burn). That trade is absurd.
    if rate > spec.raw.get("max_fallback", 0.01):
        return False, f"it raises a bucket past the source grid ({pct(rate)} of hands: {'; '.join(over)})"
    return True, (f"{pct(rate)} of hands have no cell to reweight (under the "
                  f"{spec.raw.get('max_fallback', 0.01) * 100:.2f}% budget)" if rate else "")


def reweight_table(spec, tag, deck_path, src_raw):
    """Retarget `src_raw`'s cell values to this arm's counts. No rollouts -- seconds, not minutes.

    This is `MTG_KEEP_MERGE` with ONE input and a different decklist on the command line: the merge
    pools rollout values from the raw and takes the deck's counts from the argument, which is exactly
    a reweight. It prints a deck-fingerprint WARNING by design; here the mismatch is the point.

    What it does and does not bracket. The fit of a table to a deck has two parts: the hand weights
    and D_opt derived from `count` (this reproduces them exactly, at the SOURCE's R -- 60 on the
    shipped tables, versus 10 for a generated bracket) and the per-cell rollout values, which were
    estimated on the source deck's library and are NOT re-estimated here. So a reweighted bracket
    bounds the weighting half at high R and says nothing about the rollout half; a generated bracket
    bounds both but carries R=10 sampling noise larger than the bias it is measuring. They are
    complementary, and the cheap one is free."""
    d = os.path.dirname(deck_path)
    out = os.path.join(d, spec.name + ".keepmodel.exhaustive.profile.json")
    log = os.path.join(spec.out, f"reweight_{tag}.log")
    for src in (spec.profile, spec.value_profile, spec.bucket_policy):
        if src and os.path.exists(src):
            subprocess.check_call(["cp", "-f", src, d])
    print(f"  {tag}: reweighting {os.path.relpath(src_raw, ROOT)} onto this arm's counts "
          f"(zero rollouts; log {os.path.relpath(log, ROOT)})")
    with open(log, "w") as f:
        subprocess.check_call([engine_bin("mtg-analyze"), deck_path],
                              stdout=f, stderr=subprocess.STDOUT, cwd=ROOT,
                              # A reweight plays no games, but the pin keeps every subprocess of a
                              # spec under one identity -- uniformity is the guarantee here.
                              env={**os.environ,
                                   "MTG_PROVIDER_DECK": os.path.abspath(spec.base_path),
                                   "MTG_KEEP_MERGE": "1",
                                   "MTG_MERGE_INPUTS": os.path.abspath(src_raw),
                                   "MTG_MERGE_OUT_PROFILE": out,
                                   "MTG_MERGE_OUT_RAW": out.replace(".profile.json", ".raw.json")})
    # Stamp the same fingerprint file `gen_table` keys reuse on, with a value it can never match.
    # Both routes write the SAME path, so without this a later generate would find a reweighted table
    # sitting under a fingerprint that says "generated at R" and reuse it.
    open(os.path.join(d, ".counts.json"), "w").write(
        json.dumps({"counts": spec.arms[tag], "R": f"reweight:{os.path.basename(src_raw)}"},
                   sort_keys=True))
    return out


def gen_table(spec, tag, deck_path, R, dry=False):
    """Generate a throwaway keep table for one combination, next to its decklist.

    The deck's play profile and value sidecar are copied in FIRST, because `RunExhaustiveKeepMode`
    resolves both directory-relative off the decklist and silently falls back to the DEFAULT profile
    when they are absent. A table generated that way is fit to a deck we do not ship (it moved the
    play digest here, and profile-less play measured Aether Vial 0.07t weaker), so this copy is
    load-bearing, not tidiness."""
    d = os.path.dirname(deck_path)
    out = os.path.join(d, spec.name + ".keepmodel.exhaustive.profile.json")
    # Reuse is keyed on the arm's exact card counts, not on the file existing: the arm directory is
    # named after the combination TAG, so editing a combination in the spec and re-running would
    # otherwise silently bracket against the previous edit's table.
    fp = os.path.join(d, ".counts.json")
    # R is part of the fingerprint for the same reason the counts are: it is not a property of the
    # arm, it is a property of the ARTIFACT, and a table generated at a different R is a different
    # apparatus (~0.03-0.06t of play quality, deck-dependent -- the size of a whole screened effect).
    want = json.dumps({"counts": spec.arms[tag], "R": R}, sort_keys=True)
    if os.path.exists(out) and os.path.exists(fp) and open(fp).read() == want:
        print(f"  {tag}: reusing {os.path.relpath(out, ROOT)}")
        return out
    if dry:
        # --dry-run says "build decks + manifest, run nothing", and generating a keep table is very
        # much running something (10-40 min). It also DELETES the stale table first, so a dry run that
        # was interrupted used to leave the arm with no table at all.
        print(f"  {tag}: WOULD generate an R={R} keep table -> {os.path.relpath(out, ROOT)}")
        return out
    for stale in (out, out.replace(".profile.json", ".raw.json"),
                  os.path.join(d, spec.name + ".keepmodel.gencache.json")):
        if os.path.exists(stale):
            os.remove(stale)
    for src in (spec.profile, spec.value_profile, spec.bucket_policy):
        if src and os.path.exists(src):
            subprocess.check_call(["cp", "-f", src, d])
    log = os.path.join(spec.out, f"keepgen_{tag}.log")
    print(f"  {tag}: generating R={R} keep table -> {os.path.relpath(out, ROOT)}  (log {os.path.relpath(log, ROOT)})")
    with open(log, "w") as f:
        subprocess.check_call([engine_bin("mtg-analyze"), deck_path,
                               "--seed", str(spec.raw.get("floor_seed", 78000001))],
                              stdout=f, stderr=subprocess.STDOUT, cwd=ROOT,
                              # An arm's OWN bracket table is still generated under the base deck's
                              # provider: the bracket bounds apparatus FIT, and letting one arm's gen
                              # run under a different archetype's heuristics would fold a provider
                              # change into what it reports as apparatus bias.
                              env={**os.environ, "MTG_KEEP_EXHAUSTIVE": "1",
                                   "MTG_KEEP_ROLLOUTS": str(R),
                                   "MTG_PROVIDER_DECK": os.path.abspath(spec.base_path)})
    open(fp, "w").write(want)
    return out


def bracket_own_tables(spec, tags, decks, R, play_prof, dry_run):
    """The "own table" side of a bracket for each tag. -> (route, own_tbl, per_arm, base_key).

    Split out of `floor()` so the screen can build the SAME brackets and run them in the same
    batch (`--with-floor`), instead of a second invocation re-running the shared cells."""
    per_arm = {t: set(spec.arms[t]) != set(spec.counts) for t in tags}
    if any(per_arm.values()):
        which = ", ".join(t for t in tags if per_arm[t])
        print(f"  ({which}: the card sets differ, so each deck is bracketed on ITS OWN R={R}"
              f" table --\n   one table for both would leave the base deck's dropped card unbucketed)")
    # REWEIGHT vs GENERATE, per tag. A count-only edit needs no rollouts at all: the shipped raw
    # already holds a value for every cell the arm can draw, and retargeting it to the arm's counts is
    # seconds instead of 10-40 minutes AND lands at the shipped R (60) instead of floor_R (10), which
    # is the noise that makes a generated bracket overstate its floor. What it does not do is
    # re-estimate the cell values on the arm's library, so it brackets the weighting half only --
    # `"bracket": "generate"` forces the full, noisy one.
    mode = spec.raw.get("bracket", "reweight")
    src_raw = raw_sidecar(spec.profile)
    route, own_tbl = {}, {}
    for t in tags:
        ok, why = reweight_ok(spec, t)
        if mode == "reweight" and ok and src_raw:
            route[t] = "reweight"
            if why:
                print(f"  {t}: reweighting anyway -- {why}")
            own_tbl[t] = (reweight_table(spec, t, decks[t][0], src_raw) if not dry_run
                          else os.path.join(os.path.dirname(decks[t][0]),
                                            spec.name + ".keepmodel.exhaustive.profile.json"))
        else:
            route[t] = "generate"
            if mode == "reweight" and not ok:
                print(f"  {t}: cannot reweight -- {why}")
            own_tbl[t] = gen_table(spec, t, decks[t][0], R, dry=dry_run)
    # The base deck's own table, needed only where the card SETS differ. Under the reweight route it
    # is the SHIPPED table itself -- retargeting the base's counts onto the base's own values is the
    # identity -- so that arm costs nothing at all.
    if any(per_arm[t] and route[t] == "reweight" for t in tags):
        own_tbl["base_rw"] = shipped_table(spec.profile)
    if any(per_arm[t] and route[t] == "generate" for t in tags):
        own_tbl["base_gen"] = gen_table(spec, "base", decks["base"][0], R, dry=dry_run)
    for t, tp in own_tbl.items():
        if not dry_run:
            verify_bottoming(tp, f"the {t} bracket table")

    own_app = {"own_" + t: apparatus_dir(spec.out, "own_" + t, spec.name, play_prof, tp)
               for t, tp in own_tbl.items()}
    base_key = {t: (("own_base_rw" if route[t] == "reweight" else "own_base_gen") if per_arm[t]
                    else "own_" + t) for t in tags}
    return route, own_tbl, own_app, per_arm, base_key


def report_bracket(spec, got, tag, cell, R, rw, own_R, per_arm, pool):
    """One combination's bracket, computed from cells that have already run.

    Shared by `--floor` and the screen's `--with-floor`. The two differ only in whether the
    SHARED cells are their own jobs or the screen's own arms, and that is a naming difference:
    the pooled floor's shared cells reproduced the screen's per-job digests exactly
    (e41ba09a50c652f4 / 9c708dd6517a9bbc / 655678a650b9ee10 on burn), which is what makes it
    sound to run them once instead of twice."""
    e_ship, se_ship, n, id_ship = paired(got, cell["bs"], cell["vs"])
    e_own,  se_own,  _, id_own  = paired(got, cell["bo"], cell["vo"])
    # Difference-of-differences over the SAME game indices -- pair it too, or the two deltas'
    # shared game-to-game variance is counted twice and the bias looks far noisier than it is.
    common = sorted(set.intersection(*[set(got[c]) for c in cell.values()]))
    B = [(got[cell["vo"]][g] - got[cell["bo"]][g]) -
         (got[cell["vs"]][g] - got[cell["bs"]][g]) for g in common]
    bias, se_b = st.mean(B), st.pstdev(B) / math.sqrt(len(B))
    fl = abs(bias) + 2 * se_b

    print(f"\n=== {tag} ===   {len(common):,} paired games, d{spec.depth} budget {spec.budget}ms\n")
    print(f"  {'apparatus':28s} {'delta':>9s} {'se':>8s} {'ident':>7s}")
    shared_lbl = ("shared (pool R=%d) table" % R if pool
                  else "shared (shipped) table")
    print(f"  {shared_lbl:28s} {e_ship:+9.4f} {se_ship:8.4f} {id_ship:6.1f}%")
    own_lbl = ((f"each arm's own R={own_R}" if per_arm else f"{tag} own R={own_R}")
               + (" (reweighted)" if rw else " table"))
    print(f"  {own_lbl:28s} {e_own:+9.4f} {se_own:8.4f} {id_own:6.1f}%")
    print(f"\n  apparatus bias               {bias:+9.4f} {se_b:8.4f}   "
          f"(t = {bias/se_b if se_b else float('nan'):+.2f})")
    if pool:
        # "Each table flatters the deck it was fit to" is a shipped-table reading, and it does NOT
        # carry over to the pool route: the union REFINES every arm's partition (it holds every
        # card any arm plays), so the pool table is finer than any arm's own, not merely foreign
        # to it. All four nulls measured on burn came out NEGATIVE -- the pool table played each
        # arm slightly FASTER than its own table. No expected sign here; read the nulls below.
        print("     (the pool table REFINES every arm's partition, so neither sign is 'expected'"
              " -- read the per-arm nulls)")
    else:
        print(f"     {'(each table flatters the deck it was fit to -- the expected direction)' if bias < 0 else '(the shared table flatters the VARIANT -- unexpected; read the cells before trusting it)'}")
    print(f"  floor = |bias| + 2se          {fl:9.4f}")
    print(f"  effect / floor                {abs(e_ship)/fl if fl else float('inf'):9.2f}x")
    # The two WITHIN-deck nulls the bias is the difference of. Reporting only the variant's (what
    # this used to do) hides where a bias comes from: a bracket is only worrying when the two
    # nulls DIFFER, and two large equal nulls are a level difference that cancels. Against a
    # shipped high-R table expect both POSITIVE and large (an R=<floor_R> table plays ~0.032-0.06t
    # weaker, deck-dependent) -- which is why the bracket OVERSTATES the floor.
    print("\n  per-arm nulls, own table vs the shared one (positive = the OWN table plays weaker);"
          f"\n  the bias above is exactly their difference, null({tag}) - null(base):")
    for lbl, a, b in (("base", cell["bs"], cell["bo"]), (tag, cell["vs"], cell["vo"])):
        c, se_c, _, id_c = paired(got, a, b)
        # A null of exactly 0 / 100% identical is not a suspicious result, it is the same cell twice:
        # under reweighting the base deck's "own" table IS the shipped one (retargeting the base's
        # counts onto the base's own values is the identity), so the driver runs it once. The bias
        # then reduces to the variant's null alone, which is the honest reading.
        same = a == b
        print(f"    {lbl:24s} {c:+9.5f} {se_c:8.5f} {id_c:6.1f}%"
              + ("   <- the same cell: this deck's own table IS the shared one" if same else ""))
    if rw:
        print(f"\n  NOTE this bracket was REWEIGHTED, not generated: the shipped raw's cell values"
              f"\n  retargeted to {tag}'s counts (zero rollouts, R={own_R}). It reproduces the hand"
              f"\n  weights and D_opt a table fit to {tag} would have, at high R -- but the cell"
              "\n  values were estimated on the BASE deck's library and are not re-estimated, so it"
              "\n  bounds the WEIGHTING half of the fit only. `\"bracket\": \"generate\"` runs the"
              f"\n  full one at R={R}, which bounds both halves and carries R={R} noise larger than"
              "\n  the bias it measures.")
    if pool:
        print(f"  NOTE the shared arm is itself an R={R} POOL table here, not the shipped R=60 one,"
              f" so\n  the usual 'the bracket plays ~0.032t weaker' asymmetry does NOT apply --"
              f" both arms\n  are low-R, and what is left is the fit difference between union and"
              " combination.")
    if fl and abs(e_ship) / fl < 3:
        print("\n  VERDICT: the effect does NOT clear its floor by 3x. Treat it as UNRESOLVED, not")
        print("  refuted: either the edit is genuinely small, or the shared apparatus is doing the")
        print("  work. Only a high-R regeneration settles it -- at low R the table's own regret is")
        print("  larger than the bias, so re-running this bracket bigger will not help.")
    else:
        print("\n  VERDICT: the effect clears its floor by 3x+ -- the shared apparatus is not")
        print("  producing it. The floor is a screening guard, not a confidence interval.")


def floor(spec, tags, dry_run):
    """Bracket one or more combinations' apparatus bias -- ALL of them in ONE pooled batch.

    Per tag the bracket is 4 cells (2 decks x 2 tables), but the cells OVERLAP: `base` under the
    shared apparatus is the same job for every tag, and so is the base deck's own table whenever the
    edits drop a card. So T combinations cost 2T+2 cells rather than 4T, in one queue rather than T
    queues -- which is the difference CLAUDE.md's pooling rule is about: T separate invocations strand
    cores on each one's load-imbalance tail, and the table generations between them are serial."""
    tags = [t.strip() for t in (tags.split(",") if isinstance(tags, str) else tags) if t.strip()]
    bad = [t for t in tags if t not in spec.arms or t == "base"]
    if bad or not tags:
        raise SystemExit(f"--floor wants one or more of: "
                         f"{', '.join(t for t in spec.arms if t != 'base')}"
                         + (f"  (unknown: {', '.join(bad)})" if bad else ""))
    pf = gate(spec)
    shipped = spec.profile
    ship_path, ship_ek = table_meta(shipped)
    bkts = None if ship_ek is None else ship_ek["buckets"]
    if bkts is not None:
        verify_table_for_deck(ship_ek, spec.counts, "the shipped keep table", ship_path)
    if bkts is None:
        raise SystemExit("no shared keep table -> the apparatus is deck-INDEPENDENT, so there is no\n"
                         "table bias to bracket (measured -0.0003 on a -0.20 effect). Nothing to do.")

    os.makedirs(spec.out, exist_ok=True)
    # Whatever the screen would PLAY with, the bracket has to play with too, or it brackets a
    # different measurement. An introduced card with no card_scores entry is scored as an empty slot
    # in the one arm that holds it (ComputeHandScore skips unknown names), so the screen pools the
    # scores -- and a bracket that skipped that step would fold the card_scores asymmetry into what it
    # reports as apparatus bias.
    play_prof = spec.profile
    if pf["unscored"] and spec.raw.get("pool_profile") is not False:
        print(f"  card scores    absent for {', '.join(pf['unscored'])} -> pooling (as the screen does)")
        play_prof = pool_profile(spec, pf["unscored"])
    decks = {t: spec.write_arm(t, os.path.join(spec.out, t)) for t in ["base"] + tags}
    R = int(spec.raw.get("floor_R", 10))

    # Bracket what the SCREEN actually runs -- which means the apparatus is chosen from EVERY arm of
    # the spec, not just the bracketed ones. That used to be "the shipped table, or nothing", and the
    # nothing case refused, leaving the edit kind with the biggest apparatus question (an introduced
    # card) with no bracket at all. Since the screen now falls back to a POOL table rather than to no
    # table, the shared apparatus always exists and is always bracketable.
    tbl = {n for b in bkts for n in b}
    uncovered = sorted({c for a in spec.arms.values() for c in a} - tbl)
    worst = 0.0 if uncovered else max(
        fallback_rate(bkts, spec.counts, c)[0] for c in spec.arms.values())
    print(f"floor bracket for {', '.join(repr(t) for t in tags)}")
    if uncovered or worst > spec.raw.get("max_fallback", 0.01):
        why = (f"the shipped table does not bucket {', '.join(uncovered)}" if uncovered
               else f"{pct(worst)} composition fall-through")
        # RULE 0a: "pool_table": false disables the automatic union path. The SCREEN path honours it
        # (see the `is not False` test above); this one did not, so a spec that set it still had a
        # union table built underneath it the moment an arm introduced a card -- silently, because
        # the bracket runs after the screen has already printed its apparatus. Refuse instead of
        # falling back: the alternative apparatus (drop the table) is a different measurement, not a
        # smaller one, and choosing it silently is how the 74-card / 1,167,340-cell waste happened.
        if spec.raw.get("pool_table") is False:
            raise SystemExit(
                f"--floor wants a POOL table ({why}), but this spec sets \"pool_table\": false.\n"
                "A union decklist is banned (deck-screening Rule 0a), so the bracket cannot build\n"
                "one. Give the shared apparatus coverage instead -- alias the introduced card into\n"
                "an existing bucket:\n"
                "    python3 scripts/alias_card_into_bucket.py <table.gz> <new card> <host card> <dir>\n"
                "then point the spec's \"profile\"/\"value_profile\" at that directory. Or drop\n"
                "\"pool_table\": false if a union table really is wanted for this spec.")
        print(f"  the screen's apparatus is a POOL table ({why})\n")
        shared, shared_gen = pool_table(spec, why, dry=dry_run), union_counts(spec)
        if not dry_run:
            verify_coverage(table_buckets(shared), shared_gen, spec, "the pool table")
            verify_bottoming(shared, "the pool table")
    else:
        shared, shared_gen = shipped_table(shipped), spec.counts
        print(f"  shared table   {describe_table(ship_path, ship_ek)}")
        # A shipped table is an artifact of the commit it was generated on; the bracket tables are
        # generated NOW. Every other skill in this repo has a Rule 0 about that (artifacts are
        # engine-state fingerprints), and the bracket is the one place here that MIXES two engine
        # states inside one difference-of-differences. It is on top of the R difference, not instead
        # of it, and it is a caveat rather than a defect -- there is no cheaper reference.
        head = head_commit()
        if ship_ek.get("commit") and head and not ship_ek["commit"].startswith(head):
            print(f"                 NOTE this bracket mixes engine states: the shared arm's table was"
                  f" built at\n                 {ship_ek['commit']}, the bracket's at {head}. Read the"
                  " nulls with that in mind.")

    # Which table each deck's "own" cell runs under. ONE table across both own-cells keeps that delta
    # internally consistent, and it is the right choice whenever the two arms hold the same CARDS --
    # only the counts differ, so the variant's table buckets everything the base plays. It becomes the
    # wrong choice the moment the edit DROPS a card: the variant's table then has no bucket at all for
    # a card the base deck still plays, and the base__own cell silently loses the table on every hand
    # holding one -- 40.0% of hands for a 4-of swap (burn's 4 Skullcrack -> 4 Lava Spike), on ONE arm.
    # That is an order of magnitude more than the fit bias this bracket exists to measure, and it
    # inflates the floor in a way no amount of games can average out.
    # So when the card SETS differ, each deck's own cell gets its own table. The bracket then has no
    # fall-through in any cell, and the difference-of-differences decomposes exactly into two
    # WITHIN-deck nulls (bias = [var@own - var@shared] - [base@own - base@shared]) -- so the level
    # difference between two distinct tables cancels rather than leaking into a delta.
    route, own_tbl, own_app, per_arm, base_key = bracket_own_tables(spec, tags, decks, R, play_prof,
                                                                     dry_run)
    # The CELLS are deduped across tags: `base` under the shared table is one job however many
    # combinations are bracketed.
    apps = {"ship": apparatus_dir(spec.out, "ship", spec.name, play_prof, shared), **own_app}
    # Two apparatus keys can resolve to the SAME table -- most often when the edits drop a card and
    # the brackets are reweighted, because then the base deck's "own" table IS the shipped one. Left
    # alone that runs an identical 20,000-game cell twice under two names. Canonicalise by the table
    # the key actually points at.
    tables = {"ship": shared, **{k: own_tbl[k[4:]] for k in own_app}}
    first, canon = {}, {}
    for k in ["ship"] + sorted(own_app):
        canon[k] = first.setdefault(os.path.realpath(tables[k]), k)
    base_key = {t: canon[base_key[t]] for t in tags}

    # The counts each table was GENERATED for -- what `fallback_rate`'s caps must come from. A base
    # table (shipped, or the base deck's own) is spec.counts; a variant's own table is that arm's.
    gen_of = {"ship": shared_gen, "own_base_rw": spec.counts, "own_base_gen": spec.counts}
    gen_of.update({"own_" + t: spec.arms[t] for t in tags})
    cells = {("base", "ship"): (shared, shared_gen)}
    for t in tags:
        cells[(t, "ship")] = (shared, shared_gen)
        cells[(t, canon["own_" + t])] = (tables[canon["own_" + t]], gen_of[canon["own_" + t]])
        cells[("base", base_key[t])] = (tables[base_key[t]], gen_of[base_key[t]])

    # How much of each cell actually GETS a table. Where the bracket runs a deck under a table fit to
    # the other, the coverage cliff is inside the measurement by design -- but it was never quantified
    # per cell. An unbucketed card (a bucket the other deck does not have at all) costs far more than
    # an overflowing one: both land as present=false, silently.
    print("\n  coverage of each cell (fraction of hands the table will NOT answer):")
    # Each table's caps come from the counts it was GENERATED for -- the base deck for the shipped
    # table, the combination for its own. Passing the arm's own counts here would silently report
    # full coverage for exactly the asymmetry the bracket exists to expose.
    for (d, a), (tp, gen) in sorted(cells.items()):
        if not os.path.exists(tp):
            print(f"    {d + ' on ' + a:32s} (table not generated yet -- dry run)")
            continue
        bk = table_buckets(tp) or []
        names = {n for b in bk for n in b}
        miss = sorted(set(spec.arms[d]) - names)
        rate, over = fallback_rate(bk, gen, spec.arms[d]) if bk and not miss else (0.0, [])
        note = (f"UNBUCKETED {', '.join(miss)} -> every hand holding one" if miss
                else (f"{pct(rate)} (composition){'  ' + '; '.join(over) if over else ''}"
                      if rate else "full"))
        print(f"    {d + ' on ' + a:32s} {note}")
    jobs = [spec.job(f"{d}__{a}", decks[d][0], decks[d][1], apps[a]) for d, a in sorted(cells)]
    print(f"\n{len(jobs)} cells x {spec.games:,} games -> ONE pooled batch"
          + (f"  ({4*len(tags)} before deduplication)" if len(tags) > 1 else ""))
    if dry_run:
        json.dump({"jobs": jobs}, open(os.path.join(spec.out, "floor.manifest.json"), "w"), indent=1)
        return 0

    got = score(run_batch(jobs, spec.out, "floor", spec.threads, pin_deck=spec.base_path),
                [j["name"] for j in jobs],
                spec.maxturn, expect=spec.games)
    for tag in tags:
        rw = route[tag] == "reweight"
        own_R = (table_meta(spec.profile)[1] or {}).get("effective_R", "?") if rw else R
        report_bracket(spec, got, tag,
                       {"bs": "base__ship", "vs": f"{tag}__ship",
                        "bo": f"base__{base_key[tag]}", "vo": f"{tag}__{canon['own_' + tag]}"},
                       R, rw, own_R, per_arm[tag], shared_gen is not spec.counts)
    return 0



def confirm(spec, tag, dry_run):
    """Re-measure ONE combination against base on a DISJOINT block of games, same apparatus.

    A screen reports the max of N noisy deltas and calls it the winner, which is optimistic even when
    every individual estimate is honest -- the arm that wins is partly the arm whose noise pointed the
    right way, and the more arms the worse it gets. This is the held-out half of the same train/test
    discipline `.claude/skills/heuristic-optimization.md` applies to a swept heuristic: pick on one
    seed block, confirm on another, report both.

    The apparatus is deliberately NOT rebuilt for the two arms that run: `only` restricts the jobs
    while the pool table and pooled card scores still come from every arm of the spec, so the two
    numbers differ in their GAMES and nothing else. Rebuilding it would make a shrunken effect
    ambiguous between selection bias and an apparatus change."""
    if tag not in spec.arms or tag == "base":
        raise SystemExit(f"--confirm wants one of: {', '.join(t for t in spec.arms if t != 'base')}")
    seed = int(spec.raw.get("confirm_seed", spec.seed + 500_000))
    if seed == spec.seed:
        raise SystemExit("confirm_seed equals the screen's seed -- that is the same games, not a "
                         "held-out block")
    print(f"held-out confirmation of '{tag}': same apparatus, seed {seed} instead of {spec.seed}\n")
    rc = screen(spec, dry_run, only=["base", tag], seed=seed, label="confirm")
    if dry_run:
        return rc

    fps = [os.path.join(spec.out, f"{spec.stem}.{k}.fingerprint.json") for k in ("screen", "confirm")]
    if all(os.path.exists(f) for f in fps):
        fa, fb = (json.load(open(f)) for f in fps)
        # The git commit is METADATA, not the fingerprint: two commits touching only this
        # driver or the docs produce identical play, and refusing across them makes
        # --confirm unusable during development (it fired on exactly that). What decides
        # play is the BINARY, which the fingerprint stamps separately.
        # `index_carry` is informational for the same reason the commit is: it does not change what
        # any game plays. The carry only ever REPLACES a game's result with the base result it has
        # PROVEN equal -- and proven on real games, every run, by the held-back verification sample.
        # So a carried screen and an uncarried confirm are the same measurement, and refusing across
        # them would assert the opposite of what the feature's own check establishes. The thing that
        # genuinely must not differ silently is the LOG SHAPE, and that is handled by
        # merge_carryfill below rather than by refusing the comparison.
        informational = {"seed", "engine_commit", "index_carry", "parent"}
        diff = sorted(k for k in set(fa) | set(fb)
                      if k not in informational and fa.get(k) != fb.get(k))
        def show(k):
            if k != "arms":
                return f"    screen  {fa.get(k)}\n    confirm {fb.get(k)}\n"
            out = ""
            for t in sorted(set(fa.get(k) or {}) | set(fb.get(k) or {})):
                ca, cb = (fa.get(k) or {}).get(t, {}), (fb.get(k) or {}).get(t, {})
                if ca != cb:
                    out += f"    {t}: " + ", ".join(
                        f"{n} {ca.get(n, 0)}->{cb.get(n, 0)}" for n in sorted(set(ca) | set(cb))
                        if ca.get(n, 0) != cb.get(n, 0)) + "\n"
            return out
        if diff:
            raise SystemExit(
                "the earlier screen did not run under this apparatus -- refusing to compare.\n"
                + "".join(f"  {k}:\n" + show(k) for k in diff)
                + "  A held-out block only tests SELECTION bias if everything except the games is\n"
                  "  held fixed; otherwise a shrunken effect is ambiguous. Re-run the screen.")
    prev = os.path.join(spec.out, f"{spec.stem}.screen.err")
    if not os.path.exists(prev):
        print("\n  (no earlier screen log beside this spec, so there is nothing to compare against --"
              "\n   this run stands on its own)")
        return 0
    a = score(prev, [spec.jname(f, t) for f in spec.formats for t in spec.arms], spec.maxturn)
    # If that screen CARRIED (index_carry), its log is short one `[win]` per skipped game and those
    # games must be re-attached before pairing -- they are ties, so pairing without them compares the
    # held-out block against a biased subset of the screen. Says so when it fires, because a silent
    # reconstruction is the kind of thing that should be visible in the output it changes.
    added = merge_carryfill(a, spec.out, spec.stem, "screen")
    if added:
        print(f"\n  (the earlier screen ran with index_carry: re-attached {added:,} skipped game(s)"
              f"\n   from its carryfill record, so the screen block below is the FULL series)")
    b = score(os.path.join(spec.out, f"{spec.stem}.confirm.err"),
              [spec.jname(f, t) for f in spec.formats for t in ("base", tag)], spec.maxturn)
    # Each format is its own held-out test: the combination can reproduce in one and shrink in the
    # other, and averaging them would hide exactly that.
    for fmt in spec.formats:
        bn, an = spec.jname(fmt, "base"), spec.jname(fmt, tag)
        if not (a.get(bn) and a.get(an)):
            print(f"\n  (the earlier screen log does not carry {an} -- nothing to compare)")
            continue
        d0, se0, n0, _ = paired(a, bn, an)
        d1, se1, n1, _ = paired(b, bn, an)
        print(f"\n  {('block' if not fmt else 'block [' + fmt + ']'):24s} {'games':>8s} {'delta':>9s}"
              f" {'se':>8s}")
        print(f"  {'screen (seed %d)' % spec.seed:24s} {n0:8,} {d0:+9.4f} {se0:8.4f}")
        print(f"  {'held out (seed %d)' % seed:24s} {n1:8,} {d1:+9.4f} {se1:8.4f}")
        # Independent blocks, so the difference's se is the root of the sum -- these are NOT paired
        # with each other (different games), which is exactly the point.
        gap = d1 - d0
        se_g = math.sqrt(se0 ** 2 + se1 ** 2)
        print(f"  {'shrinkage':24s} {'':8s} {gap:+9.4f} {se_g:8.4f}  "
              f"(t = {gap/se_g if se_g else float('nan'):+.2f})")
        if abs(gap) > 2 * se_g:
            print("  The held-out block does NOT reproduce the screen's effect. Report the held-out"
                  "\n  number, not the screen's -- the screen's is the one that was selected on.")
        else:
            print("  The held-out block reproduces the screen's effect within noise. Pool them for the"
                  f"\n  point estimate: {(d0*n0 + d1*n1)/(n0+n1):+.4f} over {n0+n1:,} games.")
    return 0


class DeckLock:
    """Refuse to run two invocations against one deck's scratch directory at the same time.

    Every arm's decklist and its `numbering.json` are rewritten per run and read by the ENGINE when
    the job runs, minutes to hours later. Two concurrent runs on one deck therefore interleave: the
    second run's numbering lands under the first run's in-flight jobs. Across two different decks
    that already cost a 20-minute generation, and it only failed loudly because burn and slivers have
    disjoint card names -- two specs over the SAME deck mis-number in silence, which is the worst
    failure this tool can have. Per-deck namespacing fixed the cross-deck case; this fixes the rest.

    A stale lock from a killed run is taken over rather than honoured (the PID check), so a crash
    never wedges the directory."""

    def __init__(self, out):
        self.path = os.path.join(out, ".lock")

    def __enter__(self):
        os.makedirs(os.path.dirname(self.path), exist_ok=True)
        if os.path.exists(self.path):
            try:
                pid = int(open(self.path).read().split()[0])
                os.kill(pid, 0)
            except (ValueError, IndexError, ProcessLookupError, PermissionError):
                pid = None
            if pid:
                raise SystemExit(
                    f"another deck_compare run holds {os.path.relpath(self.path, ROOT)} (pid {pid}).\n"
                    "  Both would rewrite this deck's arm decklists and numbering.json while the\n"
                    "  other's jobs are still reading them -- silently mis-numbering one of the runs.\n"
                    "  Wait for it, or run the other deck.")
        open(self.path, "w").write(f"{os.getpid()} {' '.join(sys.argv[1:])}\n")
        return self

    def __exit__(self, *exc):
        try:
            if int(open(self.path).read().split()[0]) == os.getpid():
                os.remove(self.path)
        except Exception:
            pass


def head_commit():
    try:
        return subprocess.check_output(["git", "rev-parse", "--short", "HEAD"],
                                       cwd=ROOT, text=True).strip()
    except Exception:
        return None


def describe_table(path, ek):
    """One line saying which table this is and what engine state it encodes.

    Every sidecar records `commit` and `effective_R` and the driver surfaced neither, so a screen
    could not tell an R=60 shipped table from an R=1 leftover, nor notice that the apparatus was
    generated several hundred commits ago. Within one screen that is symmetric and harmless; a
    `--floor` MIXES a shipped table with one generated at HEAD, and there it is a real confound."""
    R, c = ek.get("effective_R"), ek.get("commit")
    head = head_commit()
    drift = ""
    if c and head and not (c.startswith(head) or head.startswith(c.split("+")[0])):
        drift = f" -- engine is now at {head}"
    return (f"{os.path.relpath(path, ROOT)}\n                 K={len(ek['buckets'])}, "
            f"{len(ek.get('entries') or []):,} cells, R={R or '?'}, "
            f"commit={c or 'unrecorded'}{drift}")


def shipped_table(profile_path):
    """Path of the committed sidecar the engine would auto-attach for this profile."""
    stem = re.sub(r"\.profile\.json$", "", profile_path)
    for ext in (".keepmodel.exhaustive.profile.json.gz", ".keepmodel.exhaustive.profile.json"):
        if os.path.exists(stem + ext):
            return stem + ext
    raise SystemExit(f"no committed keep table beside {profile_path}")


def report_preflight(spec):
    """`--preflight`: just the checks, exit 1 if any needs a human or an AI. Runs no games and reads
    no binary, so it is the right first call when a spec names a card for the first time."""
    pf = preflight(spec)
    print(f"base:       {spec.raw['base']}")
    print(f"profile:    {os.path.relpath(spec.profile, ROOT) if spec.profile else 'NONE'}")
    print(f"introduced: {', '.join(spec.introduced) if spec.introduced else '(none -- count changes only)'}")
    if pf["missing"]:
        print(f"\nNOT IMPLEMENTED: {', '.join(pf['missing'])}")
    for g in pf["gaps"]:
        print(f"\nGAPS in {g['card']}:\n  " + "\n  ".join(g["gaps"]))
    if pf["unscored"]:
        print(f"\nNO card_scores ENTRY: {', '.join(pf['unscored'])}"
              "\n  (the screen pools one automatically; it costs one analyzer run over the union deck)")
    bkts = table_buckets(spec.profile)
    if bkts is not None and not (set(spec.introduced) - {n for b in bkts for n in b}):
        for tag, counts in spec.arms.items():
            rate, over = fallback_rate(bkts, spec.counts, counts)
            if over:
                print(f"\nCOMPOSITION FALL-THROUGH in '{tag}': {pct(rate)} of hands\n  raised past "
                      "what the table enumerated: " + "; ".join(over) +
                      "\n  (silent heuristic fallback on this arm only; the screen drops the table from"
                      "\n   EVERY arm above 1%, which is symmetric but costs ~22x per game)")
    report_gaps(spec)
    guard_msg = None
    try:
        control_guard(spec)
    except SystemExit as e:
        guard_msg = str(e)
    if guard_msg:
        print("\n" + guard_msg)
    if not (pf["missing"] or pf["gaps"] or guard_msg):
        print("\nOK -- nothing here needs a human. Run the screen.")
        return 0
    print()
    try:
        refuse_on_cards(pf)
    except SystemExit as e:
        print(e)
    return 1


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("spec")
    ap.add_argument("--dry-run", action="store_true", help="build decks + manifest, run nothing")
    ap.add_argument("--preflight", action="store_true",
                    help="run only the card/apparatus checks (exit 1 if one needs implementing)")
    ap.add_argument("--floor", metavar="TAG[,TAG...]",
                    help="bracket combinations' apparatus bias floor (comma-separated = one batch)")
    ap.add_argument("--with-floor", metavar="TAG[,TAG...]",
                    help="run the screen AND those combinations' bias brackets in ONE batch")
    ap.add_argument("--confirm", metavar="TAG",
                    help="re-measure ONE combination on held-out seeds (the screen's winner is "
                         "selection-biased)")
    args = ap.parse_args()
    spec = Spec(args.spec)
    if args.preflight:
        return report_preflight(spec)
    if args.with_floor and (args.floor or args.confirm):
        raise SystemExit("--with-floor is part of a screen; do not combine it with --floor/--confirm")
    if args.floor and args.confirm:
        raise SystemExit("--floor and --confirm answer different questions (apparatus bias vs "
                         "selection bias); run them separately")
    if not args.dry_run:
        pgo_ensure()
    print(f"engine: {engine_bin('mtg')} ({engine_kind(engine_bin('mtg'))})", flush=True)
    with DeckLock(spec.out):
        if args.floor:
            return floor(spec, args.floor, args.dry_run)
        if args.confirm:
            return confirm(spec, args.confirm, args.dry_run)
        return screen(spec, args.dry_run, with_floor=args.with_floor)


if __name__ == "__main__":
    sys.exit(main())
