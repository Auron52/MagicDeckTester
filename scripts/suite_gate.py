#!/usr/bin/env python3
"""REGRESSION-SUITE MEMBERSHIP GATE -- a required step of deck analysis, and a HARD BLOCK on the
value-leaf and mulligan-profile generators.

WHY THIS EXISTS (user directive, 2026-09-26)
--------------------------------------------
Adding a deck to `test/regression_cases.sh` was documented as a step of `analyze-deck` but nothing
enforced it, so it was simply skipped. The failure is quiet and compounding:

  * **Nothing watches the deck's play.** `verify_deck.py` already says so, in a DISCLOSURE nobody has
    to act on: *"<deck> is NOT a regression case, so NO digest tracks its play -- nothing will tell you
    when this record goes stale."* A deck outside the suite has no ground truth, so no engine change
    can ever be shown to have broken it.
  * **The expensive stages get spent on unwatched play.** A value leaf and a mulligan table are fitted
    TO the deck's play and are invalidated by play-logic changes. Generating them for a deck with no GT
    is spending hours on an artifact whose foundation nothing is checking.
  * **The generators' own validation silently degrades.** `mullgen.sh`'s regression step just logs
    `not in test/regression_cases.sh -- skipping (nothing to move)` and returns 0, so the adoption
    reports PASSED having run one fewer check than it does for every other deck. That happened on
    WhiteKnights (2026-09-26), which is what prompted this gate.

So suite membership is now a PRECONDITION, enforced early and loudly, not a to-do item.

THE COST RULE: <= 0.65x HINATA PER REAL GAME, AT EACH DECK'S SHIPPED PLAY SETTING (USER 2026-12-23 / 12-24 /
12-26; the full rule is CLAUDE.md "THE COST RULE")
------------------------------------------------------------------------------------------------------------
A deck is only added if its per-game cost, NOT COUNTING the work spent inside its mulligan bottom trials, is
**no more than 0.65x Hinata's**, Hinata measured in the same pooled run. The USER's words:

  * 2026-12-23: "The ignoring bottoming here is mainly relevant to the new deck which runs heavy search and
    rollouts to determine what to bottom. It isn't relevant to Hinata because it has a keep table."; "what I
    really care about is the overall performance of the deck"; adopted partly "to avoid recurring headaches
    with agents trying to find a way around it".
  * 2026-12-24: "I am changing the bar to 0.65. There was another deck where 0.55 was significantly more
    strict than the original (in fact even 0.65 is more strict than the original) so I will go with that
    number instead. Just under 2/3 of Hinata seems okay to me."
  * 2026-12-26 (the shape): "I guess comparing play settings of the deck to play settings on Hinata is the
    primary thing. They don't need to be the same settings, but what we ship for the deck."
  * Exceptions: "there will be exceptions to that gate in rare cases just like the current one, but they will
    be rare and difficult decks. Probably one like Blood Sun would fit the bill." and "I'm the only one who
    decides when an exception is required." An agent never grants one, never argues for one as a way round
    the bar, and never changes MULTIPLE, the metric or the shape; `MTG_ALLOW_UNTESTED_DECK=1` on the
    generators is the USER's override, never an agent's.

WHAT IS GATED (cost_metric PLAY_SETTING_METRIC below)
-----------------------------------------------------
  ratio = (candidate real cost per game at ITS shipped play setting)
        / (Hinata real cost per game at HINATA's shipped play setting)        <= MULTIPLE
  in the currency the MODE picks (v6, below): WALL ms by default, UNITS (plus a time sanity check) with --contended.
  Units, wall and (when the binary prints it) thread-CPU ratios are ALWAYS printed.

  * SHIPPED PLAY SETTING = the deck's enabled `value_play` block (sidecar first, then profile): its
    target_depth and budget_ms; no enabled block -> the built-in d5 b20. One reader for it,
    test/lib/play_rows_check.py shipped_play(), the same one regression.sh uses to check its play rows.
    Hinata's is d5 b30 (value_play in Hinata.value.json).
  * A PLAY ROW is a job at that setting with the profile owning the depth: in a tier, a searched depth-5 row
    (regression.sh drops its depth, so value_play picks it) whose budget equals the shipped budget; in a
    probe manifest, a job that OMITS `depth` and whose `budget_ms` equals the shipped budget (or, for a deck
    with no enabled block, pins the shipped depth without ignore_play_profile). Standard (one-head) rows
    only: 2HG rows are reported in the shape table, never gated. When the tier's stderr (batch.err) carries
    the engine's `[play] <job> depth= budget=` lines, every gated row is checked against them.
  * REAL = minus the work inside AIEngine::BottomCards. The engine prints it per job on the batch line:
    `bottom_work=` (same currency and same counted games as `units=`) and `bottom_msec=` (same clock and
    same games as `ms=`), accumulated by the OUTERMOST BottomCards scope so a trial inside a trial is never
    counted twice. Subtracted on BOTH sides (Hinata's keep table makes its share ~0, so no special case). A
    batch line WITHOUT those fields came from an older binary and is refused, never read as 0.
  * WHICH CURRENCY: the mode (v5/v6 below; it replaced the v4 GATED_CURRENCY constant). Units are
    deterministic for (deck, seed, settings) and do not move with the shared box's load (USER 2026-10-15:
    "please do not make decisions based on wall-clock"); CLAUDE.md's rule says to measure "in work units
    (deterministic) with ms beside them". But units are NOT a uniform cross-deck currency, in both directions:
      - UNDER-charge: the base unit is one simulated rollout turn-step (plus search-loop sites); tree-node
        work is largely uncharged, so a model-leaf / hybrid deck does more CPU per unit than a live-rollout
        deck (1.1-1.3x on Snow, docs/design/units-are-not-shape-neutral.md; Hinata vs no-sidecar Modern
        Auras ~2.1x wall per unit in one pooled run, 2026-12-26).
      - OVER-charge, PER DECK: several re-prices bill extra units for non-rollout work only where a deck's
        provider or cards trigger them -- the plan-list price (DecisionProvider::PlanListPricePer, unit site
        plan_price: Shades ON by default at 1 unit per 4 materialised plans, Blood Sun opt-in, 0 for every
        other provider incl. Hinata's), the dead boundary-fan price (MTG_DEAD_CROSS_UNITS, default on), the
        damage-reflection fan charge (MTG_RFX_FAN_CHARGE, default on), equip-route link units, and cache-hit
        replays (MTG_CACHE_HIT_CHARGE). Each makes a budget buy roughly the deck's real wall, but it also means
        a deck's units carry an exchange rate Hinata's do not (Recursion I11 2026-12-26: 1.17x units vs ~0.56x
        wall per game against Hinata).
    So a units ratio between two decks mixes two exchange rates; the ms ratio is the wall view, from the same
    pooled run, and each deck's wall per unit is printed so the gap is visible. Measured in one pooled batch
    (2026-12-27/28): Recursion 0.621x Hinata in units but ~0.36x CPU; Flicker 0.604x units / 0.439x ms; Grozoth
    ~0.93x units but ~2.3-2.8x ms (its search nodes cost ~3.3x Hinata's wall per unit). A units-only gate can
    therefore admit a deck much SLOWER than Hinata -- which is why wall is the default gate (v6) and the units
    mode carries a time sanity check (v5).
  * v5 (USER 2026-12-28): TWO MODES, AND A TIME SANITY CHECK ON THE UNITS BAR. The USER's words, verbatim:
      - "As I said, wall time is preferred, but we need an approach that can work under contention as well.
        Regarding the reprice let's wait on that and find out how it would work after we have dealt with the
        current decks. I'll admit that A is kind of an issue. We probably shouldn't allow that. Potentially we
        could do a wall or CPU time sanity check on the bar just to make sure we aren't getting messed up by
        using units or something else that doesn't effectively track wall time."
      - "To be clear, the sanity check is not guaranteed to be 0.65 because of contention, but I think we'll
        assume that it should not be above some other number like 0.8 or 0.9 without there being an issue at
        least worthy of a re-measure."
      - "So, essentially, the expectation would be that the deck will still be faster than Hinata even in the
        worst case."
      - "But, to be clear, this is only when running under contention. If we can get more accurate wall
        numbers and find they pass the 0.65 bar we just stop."
    (A = keep units alone; the reprice, option B, is deferred: docs/design/unit-reprice-deferred.md.)
  * v6 (USER 2026-12-28, later the same day): WALL IS THE DEFAULT. v5 made the units mode the default and wall the
    opt-in `--uncontended`; the USER ruled the other way round:
      - "I think I already answered this. The real gate is wall time, but we give some leeway on those numbers if
        there is contention. We may use units or some other measure (CPU time?) for the situation where there is
        contention."
      - (2026-12-27) "If we can accurately measure wall time that is what matters. Units or CPU time would be only
        in the case where we can't measure it."
    So `--uncontended` is gone; the leeway mode is the opt-in `--contended`. The time-check constants are v5's.
    MODE 1, WALL (the default):
      - real WALL ms per game <= MULTIPLE (0.65x) Hinata's, from the SAME pooled batch, is the gate and a PASS IS
        FINAL; over it FAILS (exit 4). Units (and CPU) are printed for information and cannot fail it ("If we can
        get more accurate wall numbers and find they pass the 0.65 bar we just stop."). The reference must come
        from the same batch (a cached reference -> NOT MEASURED, exit 2). As evidence of a quiet box the gate
        prints each deck's wall/CPU ratio over its play rows (~1.0 = the workers were not descheduled); above
        ~1.10 it prints a NOTE telling the operator to re-run on a quiet box or use --contended. The NOTE never
        changes the verdict.
    MODE 2, CONTENDED (`--contended`): the box cannot give accurate wall (other agents or containers loading it),
      so the USER's leeway applies:
      - real UNITS per game <= MULTIPLE (0.65x) Hinata's is the gate;          else FAIL  (exit 4)
      - TIME ratio >= TIME_FAIL (1.0x): slower than Hinata in real time;       FAIL       (exit 4)
      - TIME_REMEASURE (0.8x) <= time ratio < 1.0x: SANITY flag -- re-measure (or investigate) before trusting
        the units verdict;                                                    exit 5, never the pass code
      - time ratio < 0.8x: PASS (exit 0), both ratios printed (0.65x..0.8x is printed, not flagged).
      TIME = real THREAD CPU per game (`cpu=` minus `bottom_cpu_msec=` on the batch line; CLOCK_THREAD_CPUTIME_ID,
      so a worker descheduled by the box's other tenants is not charged for it), from the SAME pooled batch as
      Hinata's. A binary that predates `bottom_cpu_msec=` (or a platform with no thread clock, cpu=0) falls back to
      real WALL ms per game with a printed warning (and the CPU figure with the bottoming share prorated by wall
      is printed beside it, for information only). TIME_REMEASURE is 0.8 because the USER said "like 0.8 or 0.9";
      0.8 is the default taken, and the USER may move it. TIME_FAIL is the USER's "faster than Hinata even in the
      worst case". Thread CPU does NOT remove SMT-sibling or clock-speed contention, so the time ratio is fair
      only when both decks' games ran under the same load mix: the ASSUMPTION is one pooled batch (tier or probe)
      whose pool interleaves the two decks' games. A verdict whose reference came from a different run (the
      cache) says so loudly: its time ratio compares two runs and is not evidence.
    WHEN TO USE WHICH: wall (the default) whenever the batch can run with nothing else loading the box, all of it
    pooled in one batch holding both decks. --contended only when it cannot (a shared or busy host).
  * SECONDARY, reported only: the same-shape d3 b10 ratio (real units and real ms), and the per-shape table.

THE YARDSTICK IS PINNED TO HINATA (USER 2026-10-22: "We shouldn't be arbitrarily increasing the limit.").
The rule once read "3x the most expensive deck with BOTH a value leaf and a mulligan profile", which
RATCHETS: AccomplishedAlchemist, admitted at 4,681 ms/game, became the reference and moved the limit from
5,366 to 14,042 ms/game. So the reference is Hinata (REFERENCE_KEY), changed only by the USER. The candidate
is judged against Hinata measured IN THE SAME RUN (`--cost` runs both keys in one pooled tier, or reads one
pooled probe batch holding both), never a cached number from another day, box or binary.

If the candidate is over 0.65x, it is NOT added anyway and the suite is NOT skipped: it is reported to the
user, and **making the deck fit becomes the first goal** -- ahead of the value leaf and the mulligan profile.
Routes are search and per-node performance only: never mulligan or keep policy (USER 2026-12-05), never
cutting the deck's play settings.

WHY PER GAME AND NOT TOTAL TIER TIME. Total tier core-ms is the product of intrinsic cost AND the game counts
we chose, so a slow deck given few games would "pass" a total gate. Per-game cost at the shipped setting is
the deck's own expense, invariant to sizing. Budget-0 backstop rows and d0 rows are never gated. Total tier
core-ms is still recorded (`total_core_ms`, bottoming included).

Measurements are cached in `test/suite_cost.json`. Every entry carries its `cost_metric`; an entry of
another metric (the retired 3x one, or the 12-24 draft's max-over-shapes one) is STALE: dropped on load,
never compared. Each deck is measured by a tier run FILTERED to it (`regression.sh --deck=<key>,hinata`).

A deck NOT yet in the suite has no cases to time. Time it with ONE pooled batch holding the deck's planned
rows (at least one PLAY row, see above, plus optionally a d3 b10 row) AND Hinata's play rows (profile
attached, depth omitted, budget_ms 30) and d3 b10 rows, then read that batch with `--probe`:
    python3 scripts/suite_gate.py --cost decks/<Deck> --probe <batch stdout> <manifest.json>
Candidate jobs are the manifest jobs whose `deck` is the candidate decklist, reference jobs the ones whose
`deck` is Hinata's.

USAGE
-----
    python3 scripts/suite_gate.py --require decks/<Deck>     # exit 3 if not in the suite (the BLOCK)
    python3 scripts/suite_gate.py --cost    decks/<Deck>     # measure + apply the 0.65x rule
    python3 scripts/suite_gate.py --cost    decks/<Deck> --probe OUT MANIFEST [--probe-err ERR]   # ...from a probe batch
    python3 scripts/suite_gate.py --cost    decks/<Deck> ... --contended   # a box that cannot measure wall: units + time sanity (v6)
    python3 scripts/suite_gate.py --measure decks/<Deck>     # (re)measure one deck into the cache
    python3 scripts/suite_gate.py --report                   # the whole cost table

Exit codes: 0 ok · 2 usage/internal, or NOT MEASURED (no play row at the shipped setting; or, in the default wall
mode, a reference not from the same batch) · 3 NOT IN SUITE (blocking) · 4 over the cost multiple (wall in the
default mode, units with --contended), or with --contended a time ratio >= TIME_FAIL (slower than Hinata in real
time) · 5 (--contended only) SANITY: units pass but the time ratio is >= TIME_REMEASURE -- re-measure or
investigate before trusting the units verdict (NOT a pass).
(An over-the-bar deck stays out unless the USER grants an exception; only the USER does.)
"""
import argparse
import json
import os
import re
import shlex
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from deck_registry import goldfish_disabled_reason  # noqa: E402  (the ONE modes-marker reader)

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CASES = os.path.join(ROOT, "test/regression_cases.sh")
COST_CACHE = os.path.join(ROOT, "test/suite_cost.json")
MULTIPLE = 0.65   # USER 2026-12-24 ("I am changing the bar to 0.65"); only the USER changes it
TIER = "regression"
REFERENCE_KEY = "hinata"   # the PINNED yardstick (USER 2026-10-22); see THE YARDSTICK IS PINNED above
# v4 (2026-12-26): real units AND real ms per game (minus bottom_work= / bottom_msec=) on the deck's standard play rows
# at its SHIPPED play setting (USER 2026-12-26); the v6 mode picks which one is gated. Every other metric -- v2 (the retired 3x, bottoming included) and the unlanded v3 draft
# (max over searched shapes) -- is stale: load_cache drops it, so it is never compared against a v4 number.
COST_METRIC = "play_setting_real_v4"
# v6 (USER 2026-12-28; docstring "v5"/"v6"): the gated currency follows the MODE. Default: WALL ms is gated at MULTIPLE
# and a pass is final ("The real gate is wall time, but we give some leeway on those numbers if there is contention.").
# --contended (a box that cannot give accurate wall): units are gated at MULTIPLE and a TIME ratio (thread CPU when the
# batch line carries bottom_cpu_msec=, else wall) is a sanity check: >= TIME_FAIL fails, >= TIME_REMEASURE flags a
# re-measure (exit 5). (v5 had these the other way round: units by default, wall behind --uncontended.)
# A borderline reading is re-measured on another seed (USER 2026-12-25), not settled by switching mode.
GATED_FIELD = {"wall": "cost_per_game_ms", "contended": "cost_per_game_units"}
TIME_REMEASURE = 0.8   # USER 2026-12-28: "should not be above some other number like 0.8 or 0.9 without there being an
                       # issue at least worthy of a re-measure" -- 0.8 is the default taken; the USER may move it
TIME_FAIL = 1.0        # USER 2026-12-28: "the deck will still be faster than Hinata even in the worst case"
EXIT_FAIL, EXIT_SANITY = 4, 5


# --------------------------------------------------------------------------- cases file
def _read_map(name):
    """-> {key: path} for a `declare -A <name>=( [k]=v ... )` block in regression_cases.sh.

    Parsed rather than sourced so this tool works without bash, and QUOTE-STRIPPED because the map
    value is quoted for every deck whose path contains a space ("Mirrorwing Dragon", "Melira Pod").
    mullgen.sh once reported "not in the suite" for decks that were in all three tiers by missing
    exactly that -- so the same trap is called out here.
    """
    txt = open(CASES).read()
    m = re.search(rf"declare -A {name}=\((.*?)\n\)", txt, re.S)
    if not m:
        raise SystemExit(f"{CASES}: could not find `declare -A {name}=(`")
    out = {}
    for k, v in re.findall(r"\[([A-Za-z0-9_]+)\]=(\"[^\"]*\"|\S+)", m.group(1)):
        out[k] = v.strip('"')
    return out


def _cases(tier):
    """-> [(deckkey, depth, seed, games, budget)] for SMOKE_CASES / REGRESSION_CASES / OVERNIGHT_CASES."""
    var = {"smoke": "SMOKE_CASES", "regression": "REGRESSION_CASES", "overnight": "OVERNIGHT_CASES"}[tier]
    txt = open(CASES).read()
    m = re.search(rf"^{var}=\((.*?)\n\)", txt, re.S | re.M)
    if not m:
        raise SystemExit(f"{CASES}: could not find {var}")
    out = []
    for line in m.group(1).splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        mm = re.match(r'"\s*([A-Za-z0-9_]+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(\d+)(?:\s+\d+)?\s*"', line)
        if mm:
            out.append((mm.group(1), int(mm.group(2)), int(mm.group(3)),
                        int(mm.group(4)), int(mm.group(5))))
    return out


def deck_key(deck_path):
    """-> the suite key for a decklist path, or None. Matches DECK_FILE values exactly."""
    rel = os.path.relpath(os.path.abspath(deck_path), ROOT)
    for k, v in _read_map("DECK_FILE").items():
        if v == rel:
            return k
    return None


def _on_disk(d, name):
    """-> `name` as it is spelled in directory `d` (exact first, else the unique case-insensitive
    match), or None. NOT os.path.exists: on a case-insensitive filesystem (this container's
    /workspaces) exists("decks/Soldiers/Soldiers.cod") is True for soldiers.cod, and the
    wrong-case path then misses DECK_FILE's exact value -- the gate refused Soldiers, a deck in all
    three tiers, as "NOT in the regression suite" (2026-10-08). Same rule as deck_registry.ci_entry."""
    try:
        entries = os.listdir(d)
    except OSError:
        return None
    if name in entries:
        return name
    hits = [e for e in entries if e.lower() == name.lower()]
    return hits[0] if len(hits) == 1 else None


def resolve_decklist(arg):
    """Accept a deck DIRECTORY or a decklist path; -> the decklist path, spelled as on disk.
    Mirrors mullgen.sh."""
    p = os.path.abspath(arg)
    if os.path.isfile(p):
        d, f = os.path.split(p)
        return os.path.join(d, _on_disk(d, f) or f)
    if os.path.isdir(p):
        stem = os.path.basename(p.rstrip("/"))
        for ext in (".cod", ".txt"):
            hit = _on_disk(p, stem + ext)
            if hit:
                return os.path.join(p, hit)
        for f in sorted(os.listdir(p)):
            if f.endswith((".cod", ".txt")):
                return os.path.join(p, f)
    raise SystemExit(f"no decklist found at {arg}")


# --------------------------------------------------------------------------- artifacts
def has_both_artifacts(deck_path):
    """Does this deck ship BOTH a value leaf and an exhaustive mulligan profile?

    Presence is the test, because presence IS adoption for both artifacts (the engine is
    presence-gated on each). `.gz` counts: it is the committed form.
    """
    d = os.path.dirname(os.path.abspath(deck_path))
    stem = os.path.splitext(os.path.basename(deck_path))[0]
    leaf = os.path.join(d, f"{stem}.value.json")
    prof = os.path.join(d, f"{stem}.keepmodel.exhaustive.profile.json")
    has_leaf = os.path.exists(leaf)
    has_prof = os.path.exists(prof) or os.path.exists(prof + ".gz")
    return has_leaf, has_prof


# --------------------------------------------------------------------------- cost
CACHE_NOTE = ("Per-deck suite cost, written by scripts/suite_gate.py (cost rule: CLAUDE.md 'THE COST RULE'). "
              "cost_per_game_units / cost_per_game_ms = REAL work per game (minus bottom_work= / bottom_msec=, the "
              "mulligan-bottom trials) on the deck's standard PLAY rows at its SHIPPED play setting (play.depth / "
              "play.budget_ms: the enabled value_play block, else d5 b20); cost_per_game_cpu_ms = real thread CPU (minus "
              "bottom_cpu_msec=; null on older binaries). suite_gate.py's v6 mode picks what is gated: wall by default, "
              "units with --contended (plus a time sanity check: >= 1.0x fails, >= 0.8x re-measure). "
              "d3b10_* = the same-shape secondary figure. shapes = per-shape pooled sums; total_core_ms = the whole "
              "tier for that deck, bottoming included. Rule: the gated figure <= _multiple x hinata's, both "
              "measured in the same run (USER 2026-12-24 / 12-26). An entry whose cost_metric is not _metric is "
              "STALE and ignored.")


def load_cache():
    """The cost cache, with every entry measured under ANOTHER metric dropped: a stale number (the retired 3x
    metric, or the 12-24 draft's max-over-shapes one) must be re-measured, never compared against a current one."""
    cache = None
    if os.path.exists(COST_CACHE):
        try:
            with open(COST_CACHE) as f:
                cache = json.load(f)
        except (ValueError, OSError):
            cache = None
    if not isinstance(cache, dict) or not isinstance(cache.get("decks"), dict):
        cache = {"decks": {}}
    cache["decks"] = {k: e for k, e in cache["decks"].items()
                      if isinstance(e, dict) and e.get("cost_metric") == COST_METRIC}
    cache.update({"_note": CACHE_NOTE, "_metric": COST_METRIC, "_multiple": MULTIPLE})
    return cache


def save_cache(c):
    json.dump(c, open(COST_CACHE, "w"), indent=1, sort_keys=True)
    with open(COST_CACHE, "a") as f:
        f.write("\n")


JOB_LINE = re.compile(r"^(\S+): played=(\d+) avg=[\d.]+ digest=\S+ ms=(\d+) units=(\d+)")
BOTTOM_FIELDS = re.compile(r"\bbottom_msec=(\d+) bottom_work=(\d+)\b")
CPU_FIELD = re.compile(r"\bcpu=(\d+)\b")                    # thread CPU, same games as ms= (BatchJobResult::cpu_ms)
BOTTOM_CPU_FIELD = re.compile(r"\bbottom_cpu_msec=(\d+)\b")   # its BottomCards share (v5; absent on older binaries)
PLAY_LINE = re.compile(r"^\[play\] (\S+) depth=(\d+) budget=(\d+)ms")


def parse_job_lines(path, want=lambda name: True):
    """-> {jobname: {games, ms, units, bottom_ms, bottom_units, cpu, bottom_cpu}} for the batch result lines in `path`.

    bottom_ms / bottom_units are None on a line without `bottom_msec=` / `bottom_work=` (a binary older
    than the bottoming accounting); pool_shapes() refuses such a job rather than reading it as 0. cpu /
    bottom_cpu are None on a line without `cpu=` / `bottom_cpu_msec=`; the time check then falls back to wall."""
    out = {}
    if not os.path.exists(path):
        return out
    for line in open(path, errors="replace"):
        line = line.strip()
        m = JOB_LINE.match(line)
        if not m or not want(m.group(1)):
            continue
        b = BOTTOM_FIELDS.search(line)
        c = CPU_FIELD.search(line)
        bc = BOTTOM_CPU_FIELD.search(line)
        out[m.group(1)] = {"games": int(m.group(2)), "ms": int(m.group(3)), "units": int(m.group(4)),
                           "bottom_ms": int(b.group(1)) if b else None,
                           "bottom_units": int(b.group(2)) if b else None,
                           "cpu": int(c.group(1)) if c else None,
                           "bottom_cpu": int(bc.group(1)) if bc else None}
    return out


def parse_play_lines(path):
    """-> {jobname: (depth, budget_ms)} from the engine's `[play] <job> depth=D budget=Bms ...` stderr lines
    (BatchRunner prints the RESOLVED play settings of every job). {} when the file is absent."""
    out = {}
    if path and os.path.exists(path):
        for line in open(path, errors="replace"):
            m = PLAY_LINE.match(line)
            if m:
                out[m.group(1)] = (int(m.group(2)), int(m.group(3)))
    return out


def parse_batch_log(path, key, tier):
    """-> parse_job_lines() for this deck's jobs (and its 2HG key's) in a tier batch log."""
    return parse_job_lines(path, lambda name: name.startswith(f"{key}_{tier}_")
                           or name.startswith(f"{key}2hg_{tier}_"))


def _load_play_rows_check():
    import importlib.util
    spec = importlib.util.spec_from_file_location("play_rows_check", os.path.join(ROOT, "test/lib/play_rows_check.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def profile_for(deck_path, key=None):
    """-> the profile path the deck plays with: DECK_PROF for a suite key, else <stem>.profile.json beside the
    decklist (BatchRunner's own default when a job names no profile)."""
    if key:
        rel = _read_map("DECK_PROF").get(key)
        if rel:
            return os.path.join(ROOT, rel)
    d = os.path.dirname(os.path.abspath(deck_path))
    stem = os.path.splitext(os.path.basename(deck_path))[0]
    return os.path.join(d, f"{stem}.profile.json")


def shipped_play(profile):
    """-> (depth, budget_ms, enabled) -- test/lib/play_rows_check.py shipped_play(), the ONE reader of a deck's
    shipped play setting (regression.sh checks its play rows with it): the enabled value_play block, sidecar
    first, else the built-in d5 b20."""
    return _load_play_rows_check().shipped_play(profile)


def pool_shapes(named_jobs):
    """[(shape, jobname, job)] -> {shape: pooled sums + per-game figures}. Seeds pool per shape (sum games, ms,
    units and the bottom cost, then divide; USER 2026-10-31). A job without the bottom fields is refused."""
    shapes = {}
    for shape, name, job in named_jobs:
        if not job["games"]:
            continue
        if job["bottom_ms"] is None or job["bottom_units"] is None:
            raise SystemExit(f"{name}: the batch line has no bottom_msec=/bottom_work= -- it came from a binary "
                             "older than the bottoming accounting, so the cost ignoring bottoming cannot be "
                             "computed. Rebuild (./build.sh) and re-measure.")
        acc = shapes.setdefault(shape, {"games": 0, "ms": 0, "bottom_ms": 0, "units": 0, "bottom_units": 0,
                                        "cpu": 0, "bottom_cpu": 0})
        for f in acc:
            v = job.get(f)
            # cpu / bottom_cpu are optional (older binaries): one job without it makes the shape's sum unknown
            acc[f] = None if (acc[f] is None or v is None) else acc[f] + v
    for acc in shapes.values():
        g = acc["games"]
        acc["ms_per_game"] = round(acc["ms"] / g, 4)
        acc["bottom_ms_per_game"] = round(acc["bottom_ms"] / g, 4)
        acc["real_ms_per_game"] = round((acc["ms"] - acc["bottom_ms"]) / g, 4)
        acc["units_per_game"] = round(acc["units"] / g, 4)
        acc["bottom_units_per_game"] = round(acc["bottom_units"] / g, 4)
        acc["real_units_per_game"] = round((acc["units"] - acc["bottom_units"]) / g, 4)
        if acc["cpu"] is not None and acc["bottom_cpu"] is not None:
            acc["real_cpu_ms_per_game"] = round((acc["cpu"] - acc["bottom_cpu"]) / g, 4)
    return shapes


def cost_entry(classified, key, tier, play):
    """classified = [(kind, shape, jobname, job)] with kind 'play' (a standard play row at the shipped setting),
    'd3b10' (standard d3 b10) or 'other'. -> the cache entry: the gated play figure, the d3 b10 secondary
    figure and the per-shape table."""
    shapes = pool_shapes([(sh, n, j) for _k, sh, n, j in classified])
    kinds = {}
    for kind, sh, _n, _j in classified:
        if kind != "other" and sh in shapes:
            kinds.setdefault(kind, set()).add(sh)

    def pooled(kind):
        shs = sorted(kinds.get(kind, ()))
        if not shs:
            return None, None, None
        g = sum(shapes[s]["games"] for s in shs)
        u = sum(shapes[s]["units"] - shapes[s]["bottom_units"] for s in shs)
        ms = sum(shapes[s]["ms"] - shapes[s]["bottom_ms"] for s in shs)
        return round(u / g, 4), round(ms / g, 4), ",".join(shs)

    def pooled_cpu(kind):
        """-> (real CPU ms/game exact, real CPU ms/game ESTIMATE, wall/CPU over the rows). Exact needs cpu= AND
        bottom_cpu_msec= on every row; the estimate (cpu= alone, an older binary) prorates the bottoming share by
        its wall share -- printed for information, never gated. cpu=0 (no thread clock) counts as absent."""
        shs = sorted(kinds.get(kind, ()))
        if not shs or any(not shapes[s]["cpu"] for s in shs):
            return None, None, None
        g = sum(shapes[s]["games"] for s in shs)
        cpu = sum(shapes[s]["cpu"] for s in shs)
        wall = sum(shapes[s]["ms"] for s in shs)
        exact = None
        if all(shapes[s]["bottom_cpu"] is not None for s in shs):
            exact = round((cpu - sum(shapes[s]["bottom_cpu"] for s in shs)) / g, 4)
        est = sum(shapes[s]["cpu"] * (1.0 - shapes[s]["bottom_ms"] / shapes[s]["ms"]) if shapes[s]["ms"]
                  else shapes[s]["cpu"] for s in shs)
        return exact, round(est / g, 4), round(wall / cpu, 4)

    pu, pms, psh = pooled("play")
    pcpu, pcpu_est, pwall_cpu = pooled_cpu("play")
    du, dms, dsh = pooled("d3b10")
    return {"key": key, "tier": tier, "cost_metric": COST_METRIC,
            "play": {"depth": play[0], "budget_ms": play[1], "value_play": bool(play[2])},
            "cost_per_game_units": pu, "cost_per_game_ms": pms, "play_shape": psh,
            "cost_per_game_cpu_ms": pcpu, "cost_per_game_cpu_ms_est": pcpu_est, "play_wall_per_cpu": pwall_cpu,
            "d3b10_units_per_game": du, "d3b10_ms_per_game": dms, "d3b10_shape": dsh,
            "shapes": shapes}


def _deck_keys(key, tier=TIER):
    """-> [key] plus its 2HG key when the tier has one."""
    keys = [key]
    if any(c[0] == f"{key}2hg" for c in _cases(tier)):
        keys.append(f"{key}2hg")
    return keys


def _run_tier(keys, tier=TIER):
    """ONE pooled tier run filtered to `keys` (regression.sh --deck=a,b,...)."""
    cmd = ["bash", "test/regression.sh"]
    if tier != "regression":
        cmd.append(f"--{tier}")
    cmd.append("--deck=" + ",".join(keys))
    print(f"  measuring: {' '.join(shlex.quote(c) for c in cmd)}", flush=True)
    log = os.path.join(ROOT, f"test/logs/{tier}/batch.log")
    before = os.path.getmtime(log) if os.path.exists(log) else None
    p = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if p.returncode not in (0, 1):   # 1 = a tier FAIL, which still produced timings
        sys.stderr.write(p.stdout[-3000:] + p.stderr[-2000:])
        raise SystemExit(f"regression.sh failed rc={p.returncode} while measuring {','.join(keys)}")
    # rc 1 is ALSO what regression.sh returns when it aborts BEFORE the batch (a unit-gate failure, a build
    # failure, a scenario abort), and then batch.log is the PREVIOUS run's. 2026-12-10 the Coin Flip gate
    # printed a stale 7.61x verdict that way (identical to the run 7 h earlier) while mtg-regression-test
    # had failed. A measurement that measured nothing must fail, never report old numbers as new.
    after = os.path.getmtime(log) if os.path.exists(log) else None
    if after is None or (before is not None and after <= before):
        sys.stderr.write(p.stdout[-3000:] + p.stderr[-2000:])
        raise SystemExit(f"regression.sh rc={p.returncode} wrote no new {log} -- it aborted before the batch "
                         f"(see the output above); nothing was measured for {','.join(keys)}")


def _check_resolved(classified, resolved, play, who):
    """Every gated play row must have RUN at the shipped setting, per the engine's own [play] line (when the
    stderr is available). A mismatch means the rows or the reader are wrong: refuse, never gate on it."""
    for kind, _sh, name, _job in classified:
        if kind == "play" and name in resolved and resolved[name] != (play[0], play[1]):
            raise SystemExit(f"{who}: job {name} ran at d{resolved[name][0]} b{resolved[name][1]} per its [play] "
                             f"line, but the shipped play setting is d{play[0]} b{play[1]} -- refusing to gate")


def measure(deck_path, key, tier=TIER, run=True):
    """Run the tier FILTERED to this deck and record its cost. -> the cache entry."""
    log = os.path.join(ROOT, f"test/logs/{tier}/batch.log")
    if run:
        _run_tier(_deck_keys(key, tier), tier)
    jobs = parse_batch_log(log, key, tier)
    if not jobs:
        raise SystemExit(f"no {tier} timings for {key} in {log} -- run "
                         f"`bash test/regression.sh --deck={key}` first")
    play = shipped_play(profile_for(deck_path, key))
    case_by_name = {f"{k}_{tier}_d{d}_s{s}": (k, d, b) for k, d, s, _g, b in _cases(tier)}
    classified = []
    for name, job in jobs.items():
        case = case_by_name.get(name)
        if case is None:
            continue
        deck, depth, budget = case
        if depth <= 0 or budget <= 0:
            continue                                   # d0 and the budget-0 backstop rows are never gated
        is2hg = deck.endswith("2hg")
        if depth == 5:                                 # regression.sh drops the depth: value_play owns it
            shape = f"{deck}_{tier}_play_d{play[0]}_b{budget}"
            kind = "play" if (budget == play[1] and not is2hg) else "other"
        else:
            shape = f"{deck}_{tier}_d{depth}_b{budget}"
            kind = "d3b10" if (depth == 3 and budget == 10 and not is2hg) else "other"
        classified.append((kind, shape, name, job))
    _check_resolved(classified, parse_play_lines(os.path.join(os.path.dirname(log), "batch.err")), play, key)
    ent = cost_entry(classified, key, tier, play)
    ent["total_core_ms"] = sum(j["ms"] for j in jobs.values())
    ent["jobs"] = len(jobs)
    ent["value_sidecar"] = has_both_artifacts(deck_path)[0]
    return ent


def measure_probe(out_path, manifest_path, deck_path, label, err_path=None):
    """Cost entry for the jobs of ONE probe batch (`out_path` = its stdout, `manifest_path` = its manifest) whose
    `deck` is `deck_path`. For a deck not yet in the suite: no tier has its cases, so its planned rows are timed in
    a pooled batch beside Hinata's play and d3 b10 rows and read here. Same metric as measure()."""
    want = os.path.realpath(deck_path)
    lines = parse_job_lines(out_path)
    classified, total, n, play = [], 0, 0, None
    for j in json.load(open(manifest_path))["jobs"]:
        if os.path.realpath(os.path.join(ROOT, j["deck"])) != want or j["name"] not in lines:
            continue
        job = lines[j["name"]]
        total += job["ms"]
        n += 1
        prof = os.path.join(ROOT, j["profile"]) if j.get("profile") else profile_for(deck_path)
        jplay = shipped_play(prof)
        if play is None:
            play = jplay
        elif jplay != play:
            raise SystemExit(f"{j['name']}: attaches a profile with play setting {jplay}, other jobs of the same "
                             f"deck {play} -- one deck, one shipped setting per probe")
        depth, budget = j.get("depth"), j.get("budget_ms")
        eff_depth = play[0] if depth is None else depth
        eff_budget = play[1] if budget is None else budget
        if eff_depth == 0 or not eff_budget:
            continue                                   # d0 and budget-0 backstop rows, as in measure()
        is2hg = j.get("opponent_heads", 1) == 2
        heads = "2hg" if is2hg else ""
        # The profile owns the depth (depth omitted), or -- no enabled block -- the shipped default depth pinned
        # without ignore_play_profile (ResolvePlaySettings gives the same d5 either way).
        owns = depth is None or (not play[2] and depth == play[0] and not j.get("ignore_play_profile"))
        if owns and eff_depth == play[0] and eff_budget == play[1]:
            kind, shape = ("other" if is2hg else "play"), f"{label}{heads}_probe_play_d{play[0]}_b{eff_budget}"
        else:
            std = eff_depth == 3 and eff_budget == 10 and not is2hg
            kind, shape = ("d3b10" if std else "other"), f"{label}{heads}_probe_d{eff_depth}_b{eff_budget}"
        classified.append((kind, shape, j["name"], job))
    if not n:
        raise SystemExit(f"no finished job in {out_path} plays {os.path.relpath(deck_path, ROOT)} "
                         f"(manifest {manifest_path})")
    _check_resolved(classified, parse_play_lines(err_path), play, label)
    ent = cost_entry(classified, label, "probe", play)
    ent["total_core_ms"] = total
    ent["jobs"] = n
    ent["value_sidecar"] = has_both_artifacts(deck_path)[0]
    return ent


def validate_probe_manifest(out_path, manifest_path):
    """Refuse a partial probe or paths that resolve in the wrong checkout."""
    lines = parse_job_lines(out_path)
    jobs = json.load(open(manifest_path))["jobs"]
    for j in jobs:
        name = j.get("name", "<unnamed>")
        for field in ("deck", "profile"):
            path = j.get(field)
            if not path:
                if field == "deck":
                    print(f"probe manifest {manifest_path}: {name} has no deck", file=sys.stderr)
                    raise SystemExit(2)
                continue
            resolved = path if os.path.isabs(path) else os.path.join(ROOT, path)
            if not os.path.isfile(resolved):
                print(f"probe manifest {manifest_path}: {name} {field}={path} does not resolve "
                      f"in {ROOT} (resolved {resolved})", file=sys.stderr)
                raise SystemExit(2)
        if name not in lines:
            print(f"probe manifest {manifest_path}: {name} has no finished result in {out_path}", file=sys.stderr)
            raise SystemExit(2)


# --------------------------------------------------------------------------- modes
BLOCK_MSG = """\
================================================================================
BLOCKED: {stem} is NOT in the regression suite.
================================================================================
Suite membership is a REQUIRED step of deck analysis and a precondition for BOTH
expensive stages (user directive, 2026-09-26). It is not a to-do item to carry.

WHY this blocks rather than warns: a deck outside the suite has NO ground truth,
so nothing detects when an engine change breaks its play -- and a value leaf and a
mulligan table are fitted TO that play. Generating them first spends hours on an
artifact whose foundation nothing is checking. `mullgen.sh` also silently drops its
own regression step for such a deck and still reports PASSED.

TO UNBLOCK:
  1. Measure the deck's cost and apply the cost rule:
         python3 scripts/suite_gate.py --cost {deck} --probe <batch stdout> <manifest>
     (one pooled batch holding the deck's planned rows -- at least one PLAY row: depth
     omitted, budget_ms = its shipped budget -- AND Hinata's play rows, b30). A deck
     may be added only if its real cost per game at ITS shipped play setting, mulligan-
     bottom trials excluded, are <= {mult:g}x Hinata's at Hinata's (the PINNED
     yardstick; USER 2026-12-24 / 12-26), timed in the same run.
  2. If it PASSES: add [{guess}] to DECK_FILE and DECK_PROF in
     test/regression_cases.sh, add cases to SMOKE_CASES / REGRESSION_CASES /
     OVERNIGHT_CASES (size from a timing probe; mirror a deck of similar speed),
     then run each tier and `--accept` to create its ground truth.
     See .claude/skills/regression-testing.md "Adding a deck to the suite".
  3. If it FAILS the rule: do NOT add it and do NOT skip the suite. REPORT IT TO
     THE USER -- getting the deck into that range becomes the FIRST GOAL, ahead of
     the value leaf and the mulligan profile. Exceptions are rare and are the
     USER's alone to grant ("I'm the only one who decides when an exception is
     required."); never ask for one as a way round the bar.
================================================================================"""


BLOCK_VERSION_MSG = """
================================================================================
BLOCKED: this VERSION of {stem} is NOT in the regression suite.
================================================================================
  generating for : {deck}
  the deck DOES have suite keys, but none of them points at this version:
{siblings}
Suite membership is per DECKLIST, not per deck folder (user directive, 2026-10-14:
*"we probably should actually enforce that the version needs to be in the
regression tests prior to both value-leaf and mulligan profile"*). A value leaf and
a keep table are fitted to the play of ONE decklist, so a sibling version's ground
truth does not cover this one -- nothing would detect an engine change breaking the
list the artifact was fitted to.

TO UNBLOCK:
  1. Measure this VERSION's cost and apply the cost rule:
         python3 scripts/suite_gate.py --cost {deck} --probe <batch stdout> <manifest>
     It may be added only if its real cost per game at ITS shipped play setting,
     mulligan-bottom trials excluded, are <= {mult:g}x Hinata's at Hinata's (the PINNED
     yardstick; USER 2026-12-24 / 12-26), timed in the same run.
  2. If it PASSES: add a *** NEW *** key [{guess}] to DECK_FILE and DECK_PROF in
     test/regression_cases.sh pointing at this version, add its cases to
     SMOKE_CASES / REGRESSION_CASES / OVERNIGHT_CASES (size from a timing probe;
     mirror the sibling version), then run each tier and `--accept` to create its
     ground truth.
  3. *** NEVER REPOINT AN EXISTING KEY AT A DIFFERENT DECKLIST. *** ONE KEY PER
     DECKLIST. A repointed key silently changes which deck it measures, so the
     committed ground truth describes a list that case no longer plays: repointing
     `kittyv2` at v3 made a stale baseline read as a +2.2620 regression
     (test/regression_cases.sh, the kittyv2 block). Add a key; never move one.
  4. A version's rows may be RETIRED later, once that version's value leaf and
     mulligan profile are finished (user, 2026-10-14) -- and for a superseded list,
     once the new version is shown to outperform it. That is a cleanup AFTER the
     fact; it is never a reason to skip the gate now.
================================================================================"""


def sibling_keys(deck_path):
    """-> [(key, relpath)] for suite keys whose decklist lives under the same top-level deck folder.

    `decks/<Deck>/...` is the family. Used to tell "this deck is not in the suite at all" apart from
    "this VERSION is not in the suite" -- two situations that need opposite advice, because the
    second one's naive key guess COLLIDES with the sibling's existing key.
    """
    rel = os.path.relpath(os.path.abspath(deck_path), ROOT)
    parts = rel.split(os.sep)
    if len(parts) < 2:
        return []
    family = os.sep.join(parts[:2]) + os.sep          # e.g. "decks/White Knights/"
    return sorted((k, v) for k, v in _read_map("DECK_FILE").items() if v.startswith(family))


def _version_key_guess(deck_path, stem, taken):
    """A key name for a versioned decklist that does NOT collide with an existing one.

    Follows the convention already in the suite (`kittyv2` / `kittyv3`): deck stem + the version
    number off the `v<N>-<slug>` folder.
    """
    base = re.sub(r"[^a-z0-9_]", "", stem.lower()) or "deckkey"
    parent = os.path.basename(os.path.dirname(os.path.abspath(deck_path)))
    m = re.match(r"v(\d+)-", parent)
    cand = f"{base}v{m.group(1)}" if m else base
    if cand not in taken:
        return cand
    n = 2
    while f"{cand}_{n}" in taken:
        n += 1
    return f"{cand}_{n}"


def mode_require(deck_path):
    key = deck_key(deck_path)
    stem = os.path.splitext(os.path.basename(deck_path))[0]
    if key:
        print(f"suite gate: {stem} is regression key `{key}` -- ok")
        return 0
    deck_rel = os.path.relpath(os.path.dirname(os.path.abspath(deck_path)), ROOT)
    sibs = sibling_keys(deck_path)
    if sibs:
        # The deck family IS in the suite but this decklist is not -- so the plain message's
        # "add [<stem>]" advice would name a key that already exists and points somewhere else.
        taken = set(_read_map("DECK_FILE"))
        listing = "\n".join(f"      {k:<16} -> {v}" for k, v in sibs)
        sys.stderr.write(BLOCK_VERSION_MSG.format(
            stem=stem, deck=deck_rel, siblings=listing,
            guess=_version_key_guess(deck_path, stem, taken), mult=MULTIPLE) + "\n")
        return 3
    guess = re.sub(r"[^a-z0-9_]", "", stem.lower()) or "deckkey"
    sys.stderr.write(BLOCK_MSG.format(stem=stem, deck=deck_rel,
                                      guess=guess, mult=MULTIPLE) + "\n")
    return 3


def _reference_entry(cache):
    """-> (key, entry) for the PINNED yardstick, or (key, None) when it is unusable. The reference must
    still carry both artifacts: if it ever loses one, the rule's premise is gone and the USER decides."""
    rel = _read_map("DECK_FILE").get(REFERENCE_KEY)
    p = os.path.join(ROOT, rel) if rel else None
    if p is None or not os.path.exists(p) or not all(has_both_artifacts(p)):
        return REFERENCE_KEY, None
    return REFERENCE_KEY, cache["decks"].get(REFERENCE_KEY)


def _fmt(x, spec):
    return "-" if x is None else format(x, spec)


def _print_shapes(label, ent):
    print(f"   {label}: {'shape':<40} {'games':>5} {'ms/g':>9} {'bottom':>9} {'real ms/g':>9}"
          f" {'units/g':>9} {'bottom':>9} {'real u/g':>9}")
    for sh, a in sorted(ent.get("shapes", {}).items()):
        print(f"   {'':<{len(label)}}  {sh:<40} {a['games']:>5} {a['ms_per_game']:>9.1f} "
              f"{a['bottom_ms_per_game']:>9.1f} {a['real_ms_per_game']:>9.1f} {a['units_per_game']:>9.0f} "
              f"{a['bottom_units_per_game']:>9.0f} {a['real_units_per_game']:>9.0f}")


def _ratio(a, b):
    return (a / b) if (a is not None and b) else None


def _time_ratio(cand, rent):
    """-> (currency, ratio, note) for the --contended time check (v5): thread CPU when BOTH decks' play rows carry cpu= AND
    bottom_cpu_msec=, else wall ms (note says why)."""
    cc, rc = cand.get("cost_per_game_cpu_ms"), rent.get("cost_per_game_cpu_ms")
    if cc is not None and rc is not None:
        return "cpu", _ratio(cc, rc), None
    return "wall", _ratio(cand.get("cost_per_game_ms"), rent.get("cost_per_game_ms")), (
        "the batch line has no bottom_cpu_msec= (a binary older than it) or cpu=0 (no thread clock) for one of the "
        "decks, so the time check uses WALL ms, which the box's other tenants can move. Rebuild (./build.sh) and "
        "re-measure for the thread-CPU check.")


def verdict(key, cand, ref, rent, cached=False, contended=False):
    """Print the v6 verdict for candidate entry `cand` against reference entry `rent`. -> exit code.

    Default (wall): wall <= MULTIPLE gates and a pass is final. contended: units <= MULTIPLE gates; time ratio >=
    TIME_FAIL fails; >= TIME_REMEASURE is the SANITY flag (EXIT_SANITY)."""
    mode = "contended" if contended else "wall"
    gated_field = GATED_FIELD[mode]
    cp, rp = cand["play"], rent["play"]
    for who, e in ((key, cand), (ref, rent)):
        if e.get(gated_field) is None:
            print(f"   {who} has NO standard play row at its shipped play setting d{e['play']['depth']} "
                  f"b{e['play']['budget_ms']} in this run (shapes measured: {', '.join(sorted(e['shapes'])) or 'none'}).")
            print("   The rule compares each deck AT ITS SHIPPED PLAY SETTING, so nothing can be gated. Time a play row")
            print("   (depth omitted, budget_ms = the shipped budget) for both decks in ONE pooled batch, or re-size")
            print("   the deck's tier play rows to the shipped budget. VERDICT: NOT MEASURED.")
            return 2
    cu, ru = cand["cost_per_game_units"], rent["cost_per_game_units"]
    cm, rm = cand["cost_per_game_ms"], rent["cost_per_game_ms"]
    ru_ratio, rms_ratio = _ratio(cu, ru), _ratio(cm, rm)
    cc, rc = cand.get("cost_per_game_cpu_ms"), rent.get("cost_per_game_cpu_ms")
    rcpu_ratio = _ratio(cc, rc)
    time_cur, time_ratio, time_note = _time_ratio(cand, rent)
    tag_u, tag_w, tag_c = ("GATED ", "report", "report") if contended else ("report", "GATED ", "report")
    if contended:
        if time_cur == "cpu":
            tag_c = "SANITY"
        else:
            tag_w = "SANITY"
    print(f"   PRIMARY (each deck at its shipped play setting, real = minus mulligan-bottom trials; mode: {mode.upper()}):")
    print(f"     {tag_u} units/game: {key} d{cp['depth']} b{cp['budget_ms']} {cu:,.0f} / {ref} d{rp['depth']} "
          f"b{rp['budget_ms']} {ru:,.0f} = {_fmt(ru_ratio, '.3f')}x")
    print(f"     {tag_w} wall ms/game: {cm:,.1f} / {rm:,.1f} = {_fmt(rms_ratio, '.3f')}x")
    if cc is not None and rc is not None:
        print(f"     {tag_c} cpu ms/game:  {cc:,.1f} / {rc:,.1f} = {_fmt(rcpu_ratio, '.3f')}x  (thread CPU)")
    else:
        ce, re_ = cand.get("cost_per_game_cpu_ms_est"), rent.get("cost_per_game_cpu_ms_est")
        if ce is not None and re_ is not None:
            print(f"     info   cpu ms/game:  {ce:,.1f} / {re_:,.1f} = {_fmt(_ratio(ce, re_), '.3f')}x  (ESTIMATE: "
                  "bottoming share prorated by wall; information only)")
        else:
            print("     cpu ms/game: not on this batch line")
    if not contended:
        print(f"     limit {MULTIPLE:g}x on WALL ms (default mode: a pass is final; units and CPU are information)")
    else:
        print(f"     limit {MULTIPLE:g}x on UNITS; time sanity on {time_cur.upper()}: >= {TIME_FAIL:.1f}x fails, "
              f">= {TIME_REMEASURE:.1f}x flags a re-measure")
    # Quiet-box evidence: wall/CPU over each deck's play rows (bottoming included). ~1.0 = the worker threads were
    # not descheduled; SMT-sibling or clock-speed contention does not show here. Printed, never used to decide.
    cw, rw = cand.get("play_wall_per_cpu"), rent.get("play_wall_per_cpu")
    if cw and rw:
        print(f"   wall/cpu over the play rows: {key} {cw:.2f}, {ref} {rw:.2f}  (~1.0 = workers not descheduled)")
        if not contended and max(cw, rw) > 1.10:
            print("   NOTE: a wall/cpu above ~1.10 suggests the box was NOT quiet, so the wall ratio may be off. Re-run the")
            print("   batch on a quiet box, or, if the box cannot be made quiet, re-gate with --contended (units + time")
            print("   sanity check). This note does not change the verdict.")
    du, dr = cand.get("d3b10_units_per_game"), rent.get("d3b10_units_per_game")
    dm, drm = cand.get("d3b10_ms_per_game"), rent.get("d3b10_ms_per_game")
    if du is not None and dr is not None:
        print(f"   SECONDARY (same shape d3 b10, reported only): units {du:,.0f} / {dr:,.0f} = {_ratio(du, dr):.3f}x; "
              f"ms {dm:,.1f} / {drm:,.1f} = {_fmt(_ratio(dm, drm), '.3f')}x")
    else:
        print("   SECONDARY (same shape d3 b10): not in this run")
    # Wall per unit, same run: how far apart the two decks' CPU-per-unit is (units are not shape-neutral).
    cpu_u, rpu_u = _ratio(cm * 1000.0, cu), _ratio(rm * 1000.0, ru)
    if cpu_u and rpu_u:
        print(f"   wall per unit (same run): {key} {cpu_u:,.1f} us, {ref} {rpu_u:,.1f} us ({ref}/{key} = "
              f"{rpu_u / cpu_u:.2f}x)")
    cl, rl = cand.get("value_sidecar"), rent.get("value_sidecar")
    if cl is not None and rl is not None and cl != rl:
        print("   NOTE: one deck ships a value sidecar and the other does not. Units under-charge model-leaf/hybrid")
        print("   tree work relative to live rollouts (docs/design/units-are-not-shape-neutral.md), so the units")
        print(f"   ratio reads the {'candidate' if rl else 'reference'} dearer than CPU would; the wall-per-unit line "
              "above sizes it for this run.")
    if cached:
        print("   WARNING: the reference is from the CACHE, not this batch. The deck's and Hinata's jobs were NOT pooled")
        print("   in one batch, so the time ratio compares two runs (different load, maybe a different binary) and is")
        print("   not evidence. The verdict that counts times both decks in ONE pooled batch.")
        if not contended:
            print("\n   VERDICT: NOT MEASURED -- the default mode gates on wall, which is only comparable within one batch.")
            return 2
    if time_note and contended:
        print(f"   WARNING: {time_note}")

    if not contended:
        if rms_ratio is not None and rms_ratio <= MULTIPLE:
            print(f"\n   VERDICT: PASS -- {key} is {rms_ratio:.3f}x {ref} in WALL ms (play settings), "
                  f"within the {MULTIPLE:g}x bar; FINAL (USER 2026-12-28: \"If we can get more accurate wall numbers "
                  "and find they pass the 0.65 bar we just stop.\"). It may be added.")
            return 0
        fails = [f"wall {_fmt(rms_ratio, '.3f')}x is over the {MULTIPLE:g}x bar"]
    else:
        fails = []
        if ru_ratio is None or ru_ratio > MULTIPLE:
            fails.append(f"units {_fmt(ru_ratio, '.3f')}x is over the {MULTIPLE:g}x bar")
        if time_ratio is not None and time_ratio >= TIME_FAIL:
            fails.append(f"time ratio >= {TIME_FAIL:.1f}x: slower than Hinata in real time "
                         f"({time_cur} {time_ratio:.3f}x)")
        if not fails:
            if time_ratio is not None and time_ratio >= TIME_REMEASURE:
                print(f"\n   SANITY: time ratio {time_ratio:.3f}x ({time_cur}) above {TIME_REMEASURE:.1f}x -- re-measure (or "
                      f"investigate) before trusting the units verdict (units {ru_ratio:.3f}x would pass).")
                print("   NOT a pass (exit 5). USER 2026-12-28: the time ratio \"should not be above some other number like")
                print("   0.8 or 0.9 without there being an issue at least worthy of a re-measure.\" Re-time both decks in")
                print("   ONE pooled batch (or on a quiet box, without --contended); if it persists, find out why units do")
                print("   not track this deck's real cost.")
                return EXIT_SANITY
            print(f"\n   VERDICT: PASS -- {key} is {ru_ratio:.3f}x {ref} in units (play settings), within the {MULTIPLE:g}x bar, "
                  f"and {_fmt(time_ratio, '.3f')}x in {time_cur} (under the {TIME_REMEASURE:.1f}x sanity line); it may be added.")
            return 0
    print(f"\n   VERDICT: FAIL -- {key} vs {ref} (play settings): " + "; ".join(fails) + ".")
    print("   Do NOT add it and do NOT skip the suite. REPORT THIS TO THE USER: getting this deck into range")
    print("   is the FIRST GOAL, ahead of the value leaf and the mulligan profile (search and per-node")
    print("   performance; never mulligan or keep policy, never the play settings). An exception is the USER's")
    print("   alone to grant.")
    return EXIT_FAIL


def _rule_text(contended):
    if not contended:
        return f"<= {MULTIPLE:g}x {REFERENCE_KEY} real WALL ms per game"
    return (f"--contended: <= {MULTIPLE:g}x {REFERENCE_KEY} real units per game; time sanity: < {TIME_FAIL:.1f}x, "
            f"re-measure at >= {TIME_REMEASURE:.1f}x")


def mode_probe(deck_path, out_path, manifest_path, err_path=None, contended=False):
    """--cost from ONE pooled probe batch (a deck not yet in the suite, or any deck timed off the tier)."""
    validate_probe_manifest(out_path, manifest_path)
    stem = os.path.splitext(os.path.basename(deck_path))[0]
    ref_rel = _read_map("DECK_FILE").get(REFERENCE_KEY)
    print(f"== suite cost gate (probe): {stem} (rule: {_rule_text(contended)}, each deck "
          f"at its shipped play setting, mulligan-bottom trials excluded, measured in the same batch)\n")
    if not ref_rel or not all(has_both_artifacts(os.path.join(ROOT, ref_rel))):
        print(f"   The pinned reference {REFERENCE_KEY} is missing or no longer has BOTH artifacts: the rule cannot")
        print("   be applied. REPORT THIS TO THE USER. VERDICT: UNGATED -- not claiming a pass.")
        return 0
    cand = measure_probe(out_path, manifest_path, deck_path, re.sub(r"[^a-z0-9_]", "", stem.lower()) or "cand",
                         err_path)
    rent = measure_probe(out_path, manifest_path, os.path.join(ROOT, ref_rel), REFERENCE_KEY, err_path)
    _print_shapes("candidate", cand)
    _print_shapes("reference", rent)
    print()
    return verdict(cand["key"], cand, REFERENCE_KEY, rent, contended=contended)


def mode_cost(deck_path, remeasure=True, contended=False):
    key = deck_key(deck_path)
    stem = os.path.splitext(os.path.basename(deck_path))[0]
    cache = load_cache()
    print(f"== suite cost gate: {stem} (rule: {_rule_text(contended)}, each deck at its "
          f"shipped play setting, mulligan-bottom trials excluded; the PINNED yardstick, measured in the same run)\n")

    if key is None:
        # A deck not yet in the suite has no cases to time, which is the chicken-and-egg this rule
        # has to survive: the cost must be knowable BEFORE the deck is added. Say so plainly and
        # point at the probe route rather than pretending to measure.
        print(f"   {stem} has no suite cases yet, so its cost cannot be read from a tier run. Time it with ONE")
        print(f"   pooled batch holding its planned play rows AND {REFERENCE_KEY}'s play rows, then:")
        print(f"       python3 scripts/suite_gate.py --cost {os.path.relpath(deck_path, ROOT)} "
              "--probe <batch stdout> <manifest>")
    else:
        # Candidate AND reference in ONE pooled run: same binary, same box, same load. Standard keys only: the
        # gated play rows and the d3 b10 secondary are one-head rows (2HG is reported by --measure-all).
        if remeasure:
            _run_tier([key] + ([] if key == REFERENCE_KEY else [REFERENCE_KEY]))
        ent = measure(deck_path, key, run=False)
        cache["decks"][key] = ent
        rel = _read_map("DECK_FILE").get(REFERENCE_KEY)
        same_run = False
        if rel and key != REFERENCE_KEY:
            # The reference from the SAME tier log (with --no-run too: one pooled run holding several candidates
            # and Hinata serves every candidate's verdict). Only a log without Hinata falls back to the cache.
            try:
                cache["decks"][REFERENCE_KEY] = measure(os.path.join(ROOT, rel), REFERENCE_KEY, run=False)
                same_run = True
            except SystemExit:
                if remeasure:
                    raise
        save_cache(cache)
        print(f"   candidate {key}: {_fmt(ent['cost_per_game_units'], ',.0f')} real units/game, "
              f"{_fmt(ent['cost_per_game_ms'], ',.1f')} real ms/game at its play setting d{ent['play']['depth']} "
              f"b{ent['play']['budget_ms']}; total {ent['total_core_ms']/1000:.1f} core-s over {ent['jobs']} jobs\n")
        _print_shapes("candidate", ent)
        if key != REFERENCE_KEY and REFERENCE_KEY in cache["decks"]:
            _print_shapes("reference", cache["decks"][REFERENCE_KEY])
        print()

    ref, rent = _reference_entry(cache)
    if rent is None:
        print(f"   The pinned reference {ref} has no current-metric cost, or no longer has BOTH a value leaf and")
        print("   a mulligan profile. The rule cannot be applied: REPORT THIS TO THE USER (the yardstick")
        print("   is theirs to change). VERDICT: UNGATED -- not claiming a pass.")
        return 0
    if key is None:
        if rent.get("cost_per_game_ms") is not None:
            print(f"   reference: {ref} at {rent['cost_per_game_ms']:,.1f} real wall ms/game "
                  f"({_fmt(rent.get('cost_per_game_units'), ',.0f')} units) at d{rent['play']['depth']} "
                  f"b{rent['play']['budget_ms']} (cached) -> a new deck's play-setting budget is about "
                  f"{MULTIPLE * rent['cost_per_game_ms']:,.1f} wall ms/game (the verdict re-times both in one batch)")
        return 0
    return verdict(key, cache["decks"][key], ref, rent, cached=not (same_run or key == REFERENCE_KEY),
                   contended=contended)


def mode_measure_all(tier=TIER, run=True):
    """Record EVERY suite deck's cost from ONE pooled full-tier run.

    Deliberately one run, not a loop of per-deck `--deck=` runs. 23 filtered runs would pay 23
    load-imbalance tails and idle the box between them -- precisely the "WAVES ARE A LOOP" defect
    CLAUDE.md forbids, and for no benefit: the full tier already pools every deck's cases into one
    queue, so its single batch.log carries all of their timings at once. It also costs less wall-clock
    than the loop it replaces.

    Never accepts: this only reads timings, so ground truth is untouched even if the tier reports drift.
    """
    log = os.path.join(ROOT, f"test/logs/{tier}/batch.log")
    if run:
        cmd = ["bash", "test/regression.sh"] + ([] if tier == "regression" else [f"--{tier}"])
        print(f"  ONE pooled tier run (no --accept, so GT is untouched): {' '.join(cmd)}", flush=True)
        before = os.path.getmtime(log) if os.path.exists(log) else None
        p = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
        if p.returncode not in (0, 1):
            sys.stderr.write(p.stdout[-3000:] + p.stderr[-2000:])
            raise SystemExit(f"regression.sh failed rc={p.returncode}")
        after = os.path.getmtime(log) if os.path.exists(log) else None
        if after is None or (before is not None and after <= before):   # aborted before the batch (see _run_tier)
            sys.stderr.write(p.stdout[-3000:] + p.stderr[-2000:])
            raise SystemExit(f"regression.sh rc={p.returncode} wrote no new {log} -- nothing was measured")
        tail = [l for l in p.stdout.splitlines() if l.startswith(("Result:", "ALL PASS", "REGRESSION"))]
        for l in tail:
            print("  " + l)
    cache = load_cache()
    n = 0
    for key in sorted(_read_map("DECK_FILE")):
        rel = _read_map("DECK_FILE")[key]
        p = os.path.join(ROOT, rel)
        if not os.path.exists(p):
            continue
        try:
            cache["decks"][key] = measure(p, key, tier=tier, run=False)
            n += 1
        except SystemExit:
            continue                      # no cases for this deck in this tier
    save_cache(cache)
    print(f"\nrecorded {n} deck(s) -> {os.path.relpath(COST_CACHE, ROOT)}")
    return mode_report()


def mode_measure(deck_path):
    key = deck_key(deck_path)
    if key is None:
        sys.stderr.write(f"{deck_path} is not in the suite -- nothing to measure\n")
        return 3
    cache = load_cache()
    cache["decks"][key] = measure(deck_path, key)
    save_cache(cache)
    e = cache["decks"][key]
    print(f"{key}: {_fmt(e['cost_per_game_units'], ',.0f')} real units/game, {_fmt(e['cost_per_game_ms'], ',.1f')} "
          f"real ms/game at d{e['play']['depth']} b{e['play']['budget_ms']}; {e['total_core_ms']/1000:.1f} core-s "
          f"-> {os.path.relpath(COST_CACHE, ROOT)}")
    return 0


def mode_report():
    cache = load_cache()
    files = _read_map("DECK_FILE")
    ref, rent = _reference_entry(cache)
    refu = rent.get("cost_per_game_units") if rent else None
    refms = rent.get("cost_per_game_ms") if rent else None
    print("real = minus mulligan-bottom trials (USER 2026-12-23); play = the deck's shipped play setting; "
          "core-s is the whole tier.")
    print("x hinata is from CACHED numbers -- a verdict re-times both decks in one run (--cost).")
    print("x h ms is wall, the default gate; x h units is the --contended gate (with a time sanity check on thread "
          "CPU, else wall) (v6).")
    print(f"{'deck':<16} {'play':>8} {'real u/g':>10} {'x h units':>9} {'real ms/g':>10} {'x h ms':>7} {'d3b10 u/g':>10}"
          f" {'core-s':>9}  leaf  mull")
    rows = []
    for k, rel in sorted(files.items()):
        p = os.path.join(ROOT, rel)
        leaf, prof = has_both_artifacts(p) if os.path.exists(p) else (False, False)
        rows.append((k, cache["decks"].get(k), leaf, prof))
    for k, e, leaf, prof in sorted(rows, key=lambda r: -((r[1] or {}).get("cost_per_game_ms") or -1)):
        flags = f"  {'Y' if leaf else '-':^4}  {'Y' if prof else '-':^4}"
        if e:
            u = e.get("cost_per_game_units")
            print(f"{k:<16} {'d%d b%d' % (e['play']['depth'], e['play']['budget_ms']):>8} {_fmt(u, ',.0f'):>10}"
                  f" {_fmt(_ratio(u, refu), '.3f'):>9} {_fmt(e.get('cost_per_game_ms'), ',.1f'):>10}"
                  f" {_fmt(_ratio(e.get('cost_per_game_ms'), refms), '.3f'):>7}"
                  f" {_fmt(e.get('d3b10_units_per_game'), ',.0f'):>10} {e['total_core_ms']/1000:>9.1f}{flags}")
        else:
            print(f"{k:<16} {'-':>8} {'-':>10} {'-':>9} {'-':>10} {'-':>7} {'-':>10} {'-':>9}{flags}   (not measured)")
    if refms is not None:
        print(f"\nreference (PINNED, USER 2026-10-22): {ref} at {refms:,.1f} real wall ms/game ({_fmt(refu, ',.0f')} "
              f"units) at d{rent['play']['depth']} b{rent['play']['budget_ms']} -> new-deck budget "
              f"{MULTIPLE * refms:,.1f} wall ms/game ({MULTIPLE:g}x, USER 2026-12-24; units "
              f"{_fmt(MULTIPLE * refu if refu is not None else None, ',.0f')} under --contended). A candidate is "
              f"judged by --cost, which re-times {ref} in the same run.")
    elif rent is not None or REFERENCE_KEY in cache["decks"]:
        print(f"\nreference {ref}: no play row at its shipped setting in the cached run -- re-measure it.")
    else:
        rel = files.get(REFERENCE_KEY)
        if rel and os.path.exists(os.path.join(ROOT, rel)) and all(has_both_artifacts(os.path.join(ROOT, rel))):
            print(f"\nreference {ref}: not measured under {COST_METRIC} yet (--cost or --measure-all measures it).")
        else:
            print(f"\nreference {ref}: missing, or no longer has BOTH artifacts -- the rule's premise is gone; "
                  "REPORT THIS TO THE USER (the yardstick is theirs).")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--require", metavar="DECK", help="exit 3 if the deck is not a regression case")
    g.add_argument("--cost", metavar="DECK",
                   help=f"measure and apply the cost rule (default: <= {MULTIPLE:g}x Hinata real WALL ms/game, same "
                        "pooled batch, a pass is final; each deck at its shipped play setting)")
    g.add_argument("--measure", metavar="DECK", help="(re)measure one deck into the cost cache")
    g.add_argument("--measure-all", action="store_true",
                   help="record every suite deck from ONE pooled full-tier run (never accepts)")
    g.add_argument("--report", action="store_true", help="print the whole cost table")
    ap.add_argument("--no-run", action="store_true",
                    help="with --cost: read the last tier log instead of re-running (candidate AND Hinata from it, so "
                         "one pooled `regression.sh --deck=a,b,hinata` run serves several candidates)")
    ap.add_argument("--probe", nargs=2, metavar=("OUT", "MANIFEST"),
                    help="with --cost: read ONE pooled probe batch (its stdout and manifest) holding the deck's "
                         "planned play rows and Hinata's play rows, instead of a tier run")
    ap.add_argument("--contended", action="store_true",
                    help=f"with --cost: the box cannot give accurate wall, so gate on real UNITS <= {MULTIPLE:g}x "
                         f"Hinata plus a time sanity check (thread CPU, else wall): >= {TIME_FAIL:.1f}x fails, "
                         f">= {TIME_REMEASURE:.1f}x is a re-measure (exit 5) (USER 2026-12-28; docstring v6)")
    ap.add_argument("--probe-err", metavar="ERR",
                    help="with --probe: the batch's stderr; every gated row is checked against its [play] line")
    a = ap.parse_args()
    # A GOLDFISH-DISABLED deck (decks/<Name>/<Name>.modes.json says "goldfish": false) is never a regression
    # case: the suite scores goldfish play, and such a deck (a parked lock / control deck) is not scored that
    # way (USER 2026-11-26: "The main thing I probably do not want yet is to have it in the regression tester
    # or generate any resources for it."). --require fails (exit 3, so mullgen.sh / valueleaf.sh refuse), and
    # --cost / --measure refuse rather than time a deck that may not enter.
    for which, arg in (("--require", a.require), ("--cost", a.cost), ("--measure", a.measure)):
        if arg:
            why = goldfish_disabled_reason(resolve_decklist(arg))
            if why:
                sys.stderr.write(f"suite gate: REFUSED ({which}) -- {arg}: {why}.\n"
                                 "   A goldfish-disabled deck may not join the regression suite (nor get a value leaf\n"
                                 "   or a keep table). Remove the marker only on the USER's decision.\n")
                return 3
    if a.report:
        return mode_report()
    if a.measure_all:
        return mode_measure_all(run=not a.no_run)
    if a.require:
        return mode_require(resolve_decklist(a.require))
    if a.probe and not a.cost:
        ap.error("--probe goes with --cost")
    if a.cost and a.probe:
        return mode_probe(resolve_decklist(a.cost), *a.probe, err_path=a.probe_err, contended=a.contended)
    if a.contended and not a.cost:
        ap.error("--contended goes with --cost")
    if a.cost:
        return mode_cost(resolve_decklist(a.cost), remeasure=not a.no_run, contended=a.contended)
    return mode_measure(resolve_decklist(a.measure))


if __name__ == "__main__":
    sys.exit(main())
