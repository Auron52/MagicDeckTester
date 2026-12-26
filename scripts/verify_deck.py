#!/usr/bin/env python3
"""scripts/verify_deck.py -- the deck-onboarding ENFORCEMENT SPINE (workstream 3).

ONE green gate. Runs the whole verification battery over a deck and exits non-zero
unless *every* blocking check is green OR its failure is a recorded user sign-off in the
per-deck ledger docs/design/analysis-<deck>.md. Emits the Stage-6a disclosure and (with
--write-ledger) records the run summary, the disclosure, and the items still pending the
user's sign-off.

The point (docs/design/deck-onboarding-hardening.md, workstream 3): the only thing that
reaches the user is an explicit approve-or-defer decision -- never a bug they had to find.
So a check that is NOT YET BUILT (workstream 2 field/clause audit, workstream 4 broadened
claude-play correctness sweep) is reported as a DISCLOSED skip, never silently omitted --
a silent skip reads as "covered" when it isn't.

Gates (blocking unless noted):
  coverage      -- scripts/analyze_deck.py --coverage-only, HARD on missing OR partial gaps
  card_costs    -- scripts/audit_card_costs.py --deck <deck> (Scryfall, this deck's cards only; the full
                   sweep of every card runs beside the unfiltered overnight tier); skipped with --no-network
  card_fields   -- workstream 2: offline diff of cards.json vs committed Scryfall snapshot
                   (mana_cost/P-T/types/keywords HARD; oracle_text advisory). Systematic
                   divergences stripped in-code; intentional per-card ones allowlisted
                   (scryfall_divergences.json). Blocking FAIL on any un-allowlisted mismatch.
  clause_ledger -- workstream 2 (every oracle clause accounted): NOT BUILT -> disclosed skip
  regression_tiers -- ALL OR NONE: the deck has rows in ALL THREE suite tiers (SMOKE / REGRESSION /
                   OVERNIGHT in test/regression_cases.sh) with accepted GT for each. Static. A PARTIAL
                   addition is a blocking FAIL that cannot be signed off; absent from ALL tiers is a
                   FAIL keyed `regression_tiers:too_slow`, sign-off-able while it does not fit.
  viewer        -- scripts/audit_viewer_decisions.py (self-guard + surface sweep)
  viewer_wiring -- every decision type the deck uses has an emitter (main.cpp) AND a GUI
                   branch (index.html), per the DECISIONS.md registry (sites 3 & 4, static)
  mismatch      -- engine MTG_FLAG_NONCONV + MTG_FD_ORACLE across seeds (no [nonconv]/[fd-diverge])
  play_invariants -- workstream 4a: drive the claude-play protocol auto-following engine
                   defaults; assert determinism + integrity + progress (runtime; --no-sweep skips)
  claude_sweep  -- workstream 4b: external-agent judgment sweep, recorded under the driver's
                   name ('## Claude-play sweep' or '## Codex-play sweep'); absent->SKIP,
                   unresolved flags->FAIL, clean->PASS (legacy gate key retained)
  suite         -- is the deck a case in test/regression_cases.sh? No cases means NO ground truth
                   watches its play, and both expensive stages are FITTED to that play, so the
                   value-leaf and mulligan generators REFUSE outright (user directive, 2026-09-26).
                   This gate is the earlier, cheaper warning; sign off `suite:not_a_case` for a deck
                   deliberately kept out. Cost rule (<= 0.65x Hinata real cost per game, each
                   deck at its shipped play setting): scripts/suite_gate.py --cost

Sign-off: the ledger's "## Approved deferrals" section (user-owned) lists keys like
`coverage:Ignoble Hierarch` or `viewer_wiring:land_entry`. A blocking failure whose every
finding key is approved is downgraded to DEFERRED (disclosed, non-blocking). Un-approved
blocking findings fail the gate.
"""
import argparse
import datetime
import json
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

BIN = str(ROOT / "build/Release/mtg")
CARDS_JSON = str(ROOT / "src/cards/data/cards.json")
DECISIONS_MD = ROOT / "tools/play/DECISIONS.md"
MAIN_CPP = ROOT / "src/main.cpp"
INDEX_HTML = ROOT / "tools/play/index.html"

PASS, FAIL, SKIP, DEFERRED, ERROR = "PASS", "FAIL", "SKIP", "DEFERRED", "ERROR"


class Gate:
    """One check's result. `findings` are (key, detail) pairs the ledger can sign off."""
    def __init__(self, name, status, blocking, summary, findings=None, disclose=None):
        self.name = name
        self.status = status          # PASS | FAIL | SKIP | DEFERRED | ERROR
        self.blocking = blocking
        self.summary = summary
        self.findings = findings or []   # list[(key, detail)] -- the sign-off-able items
        self.disclose = disclose or []   # list[str] -- disclosed (deferred/skip) notes for Stage 6a


# --------------------------------------------------------------------------- helpers
def run(cmd, env=None):
    """Run a child to COMPLETION. There is deliberately NO timeout parameter.

    CLAUDE.md: never wrap a command in a timeout -- a truncated run reads as a *result*.
    That is not theoretical here: `gate_mismatch` grepped the child's stderr for flag lines
    and ignored its return code, so a run killed at the cap produced empty stderr, zero
    flagged lines, and a confident **PASS** on a harness that never finished. The whole
    point of this spine is that nothing reaches the user except an explicit approve-or-defer,
    so a did-not-run must never be able to wear a green gate.

    The parameter is REMOVED rather than defaulted to None so that reintroducing a cap is a
    visible edit at every call site, not a one-word default nobody reads.
    """
    e = dict(os.environ)
    if env:
        e.update(env)
    try:
        p = subprocess.run(cmd, capture_output=True, text=True, env=e)
        return p.returncode, p.stdout, p.stderr
    except FileNotFoundError as exc:
        return 127, "", str(exc)


def deck_stem(deck_path):
    return Path(deck_path).stem


# --------------------------------------------------------------------------- gates
def gate_coverage(deck_path):
    """analyze_deck.py --coverage-only, HARD on missing OR partial (the plan's gap: partials exit 0)."""
    rc, out, err = run([sys.executable, str(ROOT / "scripts/analyze_deck.py"),
                        deck_path, "--coverage-only"])
    # The tool prints JSON to stdout; a fully-absent card makes it exit 1. Parse regardless.
    try:
        data = json.loads(out[out.index("{"):out.rindex("}") + 1])
    except (ValueError, json.JSONDecodeError):
        return Gate("coverage", ERROR, True,
                    f"could not parse coverage JSON (rc={rc}); tool may be dormant. stderr: {err.strip()[:200]}")
    findings, disclose = [], []
    for c in data.get("missing", []):
        name = c if isinstance(c, str) else c.get("card", str(c))
        findings.append((f"coverage:{name}", f"MISSING card not implemented: {name}"))
    for c in data.get("coverage", []):
        name, status = c.get("card"), c.get("status")
        if status == "partial":
            for g in c.get("gaps", []):
                findings.append((f"coverage:{name}", f"PARTIAL {name}: {g}"))
        for d in c.get("deferred", []):
            disclose.append(f"coverage deferral -- {name}: {d}")
    fetch_review = data.get("fetch_hold_review", {})
    if fetch_review.get("required"):
        cards = ", ".join(
            f"{c['name']} ({'hold modelled' if c['hold_modelled'] else 'immediate model'})"
            for c in fetch_review.get("cards", []))
        disclose.append(f"fetch hold review -- {cards}; record the provider timing policy in the deck analysis")
    if findings:
        return Gate("coverage", FAIL, True,
                    f"{len(findings)} missing/partial gap(s)", findings, disclose)
    return Gate("coverage", PASS, True,
                f"all {len(data.get('coverage', []))} cards full (missing=0, partial=0)",
                disclose=disclose)


def gate_card_costs(deck_path, no_network):
    if no_network:
        return Gate("card_costs", SKIP, True, "skipped (--no-network)",
                    disclose=["card_costs SKIPPED (--no-network) -- Scryfall cost/cmc reality-diff not run"])
    # A full cold sweep is ~230 cards x (round trip + 0.1s throttle), and every card Scryfall
    # 429s costs a further 1+2+4s of backoff, so a rate-limited run legitimately needs ~10 min.
    # A 300s cap once timed out on a HEALTHY audit; the cap is now gone entirely (see run()),
    # and each HTTP request carries its own socket timeout, which is what actually bounds this.
    # DECK-SCOPED (USER 2026-12-04): only this deck's cards (seconds); the full every-card sweep runs beside
    # the unfiltered overnight tier (test/regression.sh), so the whole of cards.json is still audited daily.
    rc, out, err = run([sys.executable, str(ROOT / "scripts/audit_card_costs.py"), "--deck", str(deck_path)])
    if rc == 127 or "Traceback" in err:
        return Gate("card_costs", ERROR, True, f"tool error (rc={rc}): {err.strip()[:200]}")
    # DID-NOT-RUN IS NOT A FINDING. audit_card_costs exits 1 ONLY on a real mismatch (an
    # unresolved card does not move its rc), so a 124 means the audit was killed and nothing was
    # compared. Reporting that as "1 Scryfall cost mismatch(es)" invented a defect that did not
    # exist and hid the real cause; fail closed, but say which one it is. We no longer generate
    # 124 ourselves -- this now catches a child that was killed from outside.
    if rc == 124:
        return Gate("card_costs", FAIL, True, "cost audit DID NOT COMPLETE (killed) -- no costs compared",
                    [("card_costs:*", f"cost audit did not complete: {err.strip()[:120]}; "
                                      f"no cost was compared -- this is a did-not-run, not a mismatch")])
    # THE SAME DOCTRINE, ONE STEP FURTHER: rc 2 means the audit ran to the end but Scryfall
    # rate-limited (429) or was unreachable for some cards, so their costs are UNVERIFIED. This
    # used to be invisible -- an unresolved card did not move rc, so a fully-429'd run printed
    # "All mana costs match Scryfall" and this gate reported PASS having compared nothing. Fail
    # closed and name it as a did-not-run, never as a mismatch.
    # Only the NOT COMPARED block counts as unverified. Deliberately excluded: HTTP 404 (a custom
    # card, non-fatal by policy) and the "COST OK, CASCADE NOT CROSS-CHECKED" block (the cost DID
    # verify). Both are disclosed by the audit's own output without moving this gate.
    unverified = []
    in_block = False
    for ln in out.splitlines():
        if ln.startswith("NOT COMPARED ("):
            in_block = True
            continue
        if in_block:
            if re.match(r"\s{2,}\S", ln):
                unverified.append(ln.strip())
            elif ln.strip():
                in_block = False
    if rc == 2:
        if unverified:
            why = (f"{len(unverified)} cost(s) UNVERIFIED (Scryfall rate-limited/unreachable)",
                   f"{len(unverified)} card(s) could not be fetched, so their costs were never "
                   f"compared -- a did-not-run, not a mismatch. Re-run when the rate limit clears.")
        else:
            # rc 2 with no unreachable card means nothing was compared at all (e.g. every card
            # 404'd). Still a did-not-run, but do not blame a rate limit that was not involved.
            why = ("no cost was compared at all",
                   "the audit resolved no card, so nothing was verified -- a did-not-run, not a "
                   "mismatch. Check the card file and Scryfall reachability.")
        return Gate("card_costs", FAIL, True, f"cost audit INCOMPLETE -- {why[0]}",
                    [("card_costs:*", why[1])]
                    + [(f"card_costs:{ln.split(':')[0]}", ln) for ln in unverified[:10]])
    findings = []
    if rc != 0 or "MISMATCHES" in out:
        for ln in out.splitlines():
            m = re.match(r"\s{2,}(\S.*?)\s{2,}local=", ln)
            if m:
                findings.append((f"card_costs:{m.group(1).strip()}", ln.strip()))
        if not findings:
            findings.append(("card_costs:*", f"cost audit non-zero (rc={rc})"))
        summary = f"{len(findings)} Scryfall cost mismatch(es)"
        if unverified:
            # A mismatch outranks incompleteness for the rc, but do not let the partial coverage
            # go unsaid -- fixing these findings and re-running must not read as a full green.
            summary += f"; a further {len(unverified)} cost(s) UNVERIFIED (Scryfall unreachable)"
            findings.append(("card_costs:*", f"{len(unverified)} card(s) were never compared "
                                            f"(Scryfall rate-limited/unreachable) -- this run is partial"))
        return Gate("card_costs", FAIL, True, summary, findings)
    return Gate("card_costs", PASS, True, "all mana costs match Scryfall (cost/cmc only)")


def gate_card_fields():
    """audit_card_fields.py: offline diff of cards.json against the committed Scryfall snapshot
    (mana_cost, P/T, types, keywords HARD; oracle_text advisory). Fails closed if the snapshot
    is missing/incomplete -- that is a DISCLOSED pending (run --update on a networked machine),
    never a silent pass. A hard field mismatch is a blocking FAIL."""
    rc, out, err = run([sys.executable, str(ROOT / "scripts/audit_card_fields.py"), "--json"])
    try:
        data = json.loads(out[out.index("{"):out.rindex("}") + 1])
    except (ValueError, json.JSONDecodeError):
        return Gate("card_fields", ERROR, True, f"tool error (rc={rc}): {(err or out).strip()[:200]}")
    if data.get("reason") == "snapshot_missing":
        return Gate("card_fields", SKIP, True, "Scryfall snapshot not populated",
                    disclose=["card_fields SKIPPED -- src/cards/data/scryfall_reference.json is not "
                              "populated. Run `python scripts/audit_card_fields.py --update` on a "
                              "networked machine, commit the snapshot, then this becomes a live gate "
                              "(P/T, types, keywords, oracle-text reality-diff)."])
    # Intentional per-card divergences are ALLOWLISTED (scryfall_divergences.json), not
    # silently dropped -- surface each so the ledger stays honest. A stale allowlist entry
    # (no longer mismatches) is disclosed for cleanup. Neither blocks.
    disclose = [f"allowlisted divergence -- {a['name']} [{a['field']}]: {a['reason'][:150]}"
                for a in data.get("allowlisted", [])]
    disclose += [f"STALE allowlist entry -- {s['name']} [{s['field']}] no longer mismatches; "
                 f"remove from scryfall_divergences.json" for s in data.get("stale_allowlist", [])]
    disclose += [f"oracle_text advisory -- {a['name']}: {a['detail'][:160]}"
                 for a in data.get("oracle_advisories", [])]
    findings = [(f"card_fields:{m['name']}", f"{m['name']}: {'; '.join(m['issues'])}")
                for m in data.get("mismatches", [])]
    if findings:
        return Gate("card_fields", FAIL, True, f"{len(findings)} Scryfall field mismatch(es)",
                    findings, disclose)
    unfetched = data.get("unfetched", [])
    if unfetched:
        return Gate("card_fields", SKIP, True, f"snapshot incomplete ({len(unfetched)} unfetched)",
                    disclose=disclose + [f"card_fields snapshot INCOMPLETE -- {len(unfetched)} card(s) not "
                                         f"in the snapshot; run --update to reality-check them: "
                                         f"{', '.join(unfetched[:8])}{'...' if len(unfetched) > 8 else ''}"])
    n_allow = len(data.get("allowlisted", []))
    return Gate("card_fields", PASS, True,
                f"{data.get('checked', 0)} cards match snapshot (cost/PT/types/keywords)"
                + (f"; {n_allow} allowlisted divergence(s)" if n_allow else ""), disclose=disclose)


def gate_clause_ledger():
    # The "every oracle clause accounted for" intent is now covered MECHANICALLY by the
    # combination of: coverage (hard-fails on a `partial` -- an implementable clause with no
    # deferral bracket note), bracket-note deferrals (accounted-as-deferred), the viewer auditor's
    # oracle-text cross-check (dropped CHOICE clauses), and audit_card_fields' oracle-text diff
    # (fabrication/drift vs the Scryfall snapshot). A dedicated hand-populated per-clause ledger
    # would add marginal rigor at a high per-card cost, so it is deferred (disclosed) rather than
    # a silent gap.
    return Gate("clause_ledger", SKIP, False, "covered by coverage+bracket-notes+oracle-diff",
                disclose=["clause_ledger: no dedicated per-clause artifact. Its function -- every oracle "
                          "clause modeled/inert/deferred -- is covered by coverage(partial hard-stop) + "
                          "bracket-note deferrals + viewer oracle cross-check + audit_card_fields "
                          "oracle-diff. A dedicated ledger is deferred (high per-card cost, marginal "
                          "added rigor)."])


def gate_viewer(deck_path, profile, no_sweep):
    args = [sys.executable, str(ROOT / "scripts/audit_viewer_decisions.py"), deck_path]
    if profile and not no_sweep:
        args.append(str(profile))
    if no_sweep:
        args.append("--no-sweep")
    rc, out, err = run(args)
    tail = (out or err).strip().splitlines()
    tail = " | ".join(tail[-3:])[:300]
    if rc == 0:
        note = "self-guard + surface" + (" (static, --no-sweep)" if no_sweep else " sweep")
        disc = ["viewer SWEEP SKIPPED (--no-sweep) -- decision surfacing not runtime-verified"] if no_sweep else []
        return Gate("viewer", PASS, True, f"{note} clean", disclose=disc)
    return Gate("viewer", FAIL, True, f"auditor rc={rc}: {tail}",
                [("viewer:auditor", f"audit_viewer_decisions rc={rc}: {tail}")])


def _parse_decisions_registry():
    """type -> (emitter_symbol|None, gui_symbol|None) from the DECISIONS.md markdown table."""
    reg = {}
    if not DECISIONS_MD.exists():
        return reg
    for ln in DECISIONS_MD.read_text().splitlines():
        if not ln.strip().startswith("|"):
            continue
        cells = [c.strip() for c in ln.strip().strip("|").split("|")]
        if len(cells) < 5 or cells[0] in ("`type`", "type", "---") or set(cells[0]) <= {"-", " "}:
            continue
        # A row may cover SEVERAL types sharing one wiring ("`scry` / `surveil` / `reorder`"):
        # register each token separately (they share emitter + GUI symbols).
        # The type token(s) are the backticked names BEFORE any parenthesised note: a reuse row
        # reads "`choose_color` (reuse: **Utopia Sprawl** ...)", and splitting the whole cell on "/"
        # left the note glued to the token, so the row silently registered nothing and the type
        # read as unmapped (AccomplishedAlchemist 2026-10-18).
        # The FIRST row for a type is its canonical wiring; a later reuse row never overrides it.
        head = cells[0].split("(", 1)[0]
        tkeys = [t.strip("` ") for t in head.split("/")]
        tkeys = [t for t in tkeys if re.fullmatch(r"[a-z_]+", t)]
        if not tkeys:
            continue

        def sym(cell):
            m = re.search(r"`([A-Za-z_][A-Za-z0-9_]*)`", cell)
            return m.group(1) if m else None
        for tkey in tkeys:
            reg.setdefault(tkey, (sym(cells[3]), sym(cells[4])))   # emitter (main.cpp), GUI (index.html)
    return reg


def gate_viewer_wiring(deck_path):
    """Static sites 3 & 4: every decision type the deck uses has an emitter in main.cpp AND a
    GUI branch in index.html, per the DECISIONS.md registry (closes 'type surfaces, GUI missing')."""
    try:
        import audit_viewer_decisions as ava
        cards, _ = ava.load_deck_cards(deck_path, CARDS_JSON)
        expected = set()
        for c in cards:
            exp, _ = ava.expected_for_card(c)
            expected |= exp
    except Exception as exc:   # noqa: BLE001
        return Gate("viewer_wiring", ERROR, True, f"could not compute expected types: {exc}")
    # main_phase / mulligan / bottom are engine-level, not per-deck-wired card decisions.
    expected -= {"main_phase", "mulligan", "bottom"}
    if not expected:
        return Gate("viewer_wiring", PASS, True, "no card-driven decision types in this deck")
    reg = _parse_decisions_registry()
    main_src = MAIN_CPP.read_text() if MAIN_CPP.exists() else ""
    html_src = INDEX_HTML.read_text() if INDEX_HTML.exists() else ""
    findings = []
    for t in sorted(expected):
        if t not in reg:
            findings.append((f"viewer_wiring:{t}", f"type '{t}' not in DECISIONS.md registry (unmapped)"))
            continue
        emitter, gui = reg[t]
        if emitter and emitter not in main_src:
            findings.append((f"viewer_wiring:{t}", f"type '{t}': emitter {emitter} not found in main.cpp"))
        if gui and gui not in html_src:
            findings.append((f"viewer_wiring:{t}", f"type '{t}': GUI branch {gui} not found in index.html"))
    if findings:
        return Gate("viewer_wiring", FAIL, True, f"{len(findings)} wiring gap(s)", findings)
    return Gate("viewer_wiring", PASS, True,
                f"{len(expected)} type(s) wired (emitter + GUI): {', '.join(sorted(expected))}")


def _write_mismatch_manifest(path, deck_path, profile, seeds, games, depth):
    """One pooled `mtg --batch` manifest covering EVERY seed of one arm.

    CLAUDE.md forbids a loop of small invocations: each one strands cores on its own
    load-imbalance tail. Lookahead bottoming is not a manifest field -- the engine derives
    it from depth (on iff depth > 0), which is what the old `--lookahead-bottoming` flag
    did at these depths, so the two routes exercise the same play.
    """
    jobs = []
    for s in seeds:
        j = {"name": f"s{s}d{depth}", "deck": str(deck_path), "games": games,
             "seed": s, "depth": depth, "budget_ms": 20}
        if profile and Path(profile).exists():
            j["profile"] = str(profile)
        jobs.append(j)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps({"jobs": jobs}, indent=2))
    return path


def gate_mismatch(deck_path, profile, seeds, games, no_sweep):
    """Engine mismatch harnesses: no [nonconv] (search inconsistency) or [fd-diverge]
    (rollout-vs-real) across seeds. A single flagged line is a real defect (analyze-deck 5a).

    TWO arms, because both are selected by PROCESS-WIDE env vars (MTG_FLAG_NONCONV vs
    MTG_FD_ORACLE) and so cannot share one process. (The fd arm once also set MTG_FULL_DEPTH;
    that opt-in was deleted when full-depth search became the default, and the engine warns
    that it reads no such flag -- so it was dropped here, 2026-10-17. Full depth IS what runs.) That is the floor, not a
    wave: within each arm every seed is pooled into ONE `mtg --batch` queue at full threads.
    The old shape was the opposite on both counts -- one invocation per (seed, arm), each
    pinned to `--threads 1`, which is why a 2-seed run took long enough to look hung.

    A non-zero return code is an ERROR, never a pass. This gate reads the engine's STDERR for
    flag lines, so a child that died produced no lines and therefore looked clean; combined
    with the old wrapper timeout, a harness that never finished reported PASS.
    """
    if no_sweep:
        return Gate("mismatch", SKIP, True, "skipped (--no-sweep)",
                    disclose=["mismatch SKIPPED (--no-sweep) -- nonconv/fd-diverge not exercised"])
    if not Path(BIN).exists():
        return Gate("mismatch", ERROR, True, f"engine binary not built at {BIN}")
    # DISJOINT SEED RANGES. The runner seeds game gi at `base + gi`, so a job covers
    # [base, base + games). Two bases closer than `games` overlap, and an overlapping game is
    # played (and flagged) twice -- the old default `7001 7002` x 60 games reported one
    # divergent game (seed 7021) as two findings. Same rule as the overnight tier's bases.
    srt = sorted(seeds)
    for a, b in zip(srt, srt[1:]):
        if b - a < games:
            return Gate("mismatch", ERROR, True,
                        f"seed bases {a} and {b} overlap at {games} games per seed (runner seeds "
                        f"game gi at base+gi) -- space bases at least --games apart")
    scratch = ROOT / "logs/verify" / deck_stem(deck_path)
    arms = [("nonconv", 3, {"MTG_FLAG_NONCONV": "1"}),
            ("fd_oracle", 5, {"MTG_FD_ORACLE": "1"})]
    flagged = []
    for arm, depth, env in arms:
        man = _write_mismatch_manifest(scratch / f"mismatch_{arm}.json", deck_path, profile,
                                       seeds, games, depth)
        rc, out, err = run([BIN, "--batch", str(man)], env=env)
        if rc != 0:
            tail = " | ".join((err or out).strip().splitlines()[-3:])[:300]
            return Gate("mismatch", ERROR, True,
                        f"{arm} arm did NOT complete (rc={rc}) -- nothing was compared: {tail}")
        for line in err.splitlines():
            if "[nonconv]" in line or "[fd-diverge]" in line:
                flagged.append((f"mismatch:{arm}", line.strip()[:200]))
    if flagged:
        return Gate("mismatch", FAIL, True, f"{len(flagged)} nonconv/fd-diverge line(s)", flagged)
    return Gate("mismatch", PASS, True,
                f"no nonconv/fd-diverge across seeds {seeds} x {games} games (both arms completed)")


def gate_play_invariants(deck_path, profile, seeds, games, no_sweep):
    """workstream 4a (mechanical half): drive the claude-play stateless-replay protocol
    auto-following the engine's own defaults and assert protocol/engine INVARIANTS the
    autonomous smoke can't -- determinism (same CSV -> byte-identical decision block),
    integrity (valid JSON, known decision type, contiguous plan indices, clean 70/0 exit
    codes), progress (reaches a result, no runaway). A HARD violation is a real oracle/
    engine regression; cast-availability notes are advisory (cascade/vial/staged-from-exile
    legitimately cast a name not in hand)."""
    if no_sweep:
        return Gate("play_invariants", SKIP, True, "skipped (--no-sweep)",
                    disclose=["play_invariants SKIPPED (--no-sweep) -- claude-play protocol "
                              "determinism/integrity/progress not exercised"])
    if not Path(BIN).exists():
        return Gate("play_invariants", ERROR, True, f"claude-play binary not built at {BIN}")
    prof = ["--profile", str(profile)] if profile and Path(profile).exists() else []
    n_games = min(games, 4)   # a few game-indices/seed is plenty; keep the gate fast (~1s/game)
    rc, out, err = run([sys.executable, str(ROOT / "scripts/play_invariants.py"), deck_path, *prof,
                        "--seeds", ",".join(str(s) for s in seeds), "--games", str(n_games), "--json"])
    try:
        data = json.loads(out[out.index("{"):out.rindex("}") + 1])
    except (ValueError, json.JSONDecodeError):
        return Gate("play_invariants", ERROR, True, f"tool error (rc={rc}): {(err or out).strip()[:200]}")
    disclose = [f"play advisory -- seed {s} gi {gi}: {a[:150]}" for s, gi, a in data.get("advisories", [])]
    hard = data.get("hard", [])
    if hard:
        findings = [(f"play_invariants:s{s}g{gi}", f"seed {s} gi {gi}: {f}") for s, gi, f in hard]
        return Gate("play_invariants", FAIL, True, f"{len(hard)} invariant violation(s)", findings, disclose)
    return Gate("play_invariants", PASS, True,
                f"{data.get('games', 0)} game(s)/{data.get('decisions', 0)} decisions: "
                f"determinism+integrity+progress hold", disclose=disclose)


def _ledger_section(deck_path, heading):
    """Lines of a user-owned '## <heading>' section (outside the generated block), or None."""
    p = ledger_path(deck_path)
    if not p.exists():
        return None
    text = re.sub(re.escape(LEDGER_BEGIN) + r".*?" + re.escape(LEDGER_END), "", p.read_text(), flags=re.S)
    out, in_sec = [], False
    for ln in text.splitlines():
        if re.match(r"^##\s+" + re.escape(heading), ln, re.I):
            in_sec = True
            continue
        if in_sec and ln.startswith("## "):
            break
        if in_sec:
            out.append(ln)
    return out if in_sec else None


TIERS = ("smoke", "regression", "overnight")


def gate_regression_tiers(deck_path):
    """ALL OR NONE (USER 2026-09-27): "we should add to the regression test in all modes or none. None
    is only until we can optimize enough that it fits. Once it fits we add it and leave them as-is."
    Pirates' first analysis shipped with no overnight rows; Fungus (parked), Giants (never added) and
    Snow (rows, no GT) were half-in too -- a mandated step with no gate. So:
      * in every tier with accepted GT                      -> PASS
      * in SOME tiers, or rows without GT                   -> FAIL `regression_tiers:partial`, which
        must NEVER be signed off (it is always a bug)
      * in NO tier                                          -> FAIL `regression_tiers:too_slow`; the
        user may sign that off while the deck does not fit, with its measured cost in the ledger.
    Rows are found via DECK_FILE, so 2HG variants ride along. GT is required because rows added
    without a baseline strand NEW keys for whoever runs that tier next (d41561a0)."""
    cases = ROOT / "test/regression_cases.sh"
    gt = ROOT / os.environ.get("REGRESSION_GT", "test/regression_gt.txt")
    if not cases.exists():
        return Gate("regression_tiers", ERROR, True, "test/regression_cases.sh not found")
    text = cases.read_text()
    want = Path(deck_path).resolve()
    keys = set()
    m = re.search(r"^declare -A DECK_FILE=\((.*?)^\)", text, re.M | re.S)
    for km in re.finditer(r"^\s*\[([^\]]+)\]=(\"[^\"]*\"|\S+)", m.group(1) if m else "", re.M):
        if (ROOT / km.group(2).strip('"')).resolve() == want:
            keys.add(km.group(1))
    gt_text = gt.read_text() if gt.exists() else ""
    state = {}   # tier -> "ok" | "no rows" | "no GT"
    for tier in TIERS:
        am = re.search(rf"^{tier.upper()}_CASES=\((.*?)^\)", text, re.M | re.S)
        rows = [ln.strip().strip('"').split() for ln in (am.group(1) if am else "").splitlines()
                if ln.strip().startswith('"')]
        if not any(r and r[0] in keys for r in rows):
            state[tier] = "no rows"
        elif not any(re.search(rf"^{re.escape(k)}_{tier}_d", gt_text, re.M) for k in keys):
            state[tier] = "no GT"
        else:
            state[tier] = "ok"
    if all(v == "ok" for v in state.values()):
        return Gate("regression_tiers", PASS, True, f"in all 3 suite tiers with GT ({', '.join(sorted(keys))})")
    if all(v == "no rows" for v in state.values()):
        return Gate("regression_tiers", FAIL, True, "not in the regression suite (no tier)",
                    [("regression_tiers:too_slow", "absent from all three tiers -- add it to ALL of them "
                      "(analyze-deck 4-bis), or record the measured cost and get the user's sign-off "
                      "while it does not fit")])
    detail = ", ".join(f"{t}: {v}" for t, v in state.items() if v != "ok")
    return Gate("regression_tiers", FAIL, True, f"PARTIAL suite addition ({detail})",
                [("regression_tiers:partial", f"{detail} -- all tiers or none; never sign this off. "
                  "Add the missing rows and accept each tier's GT "
                  "(`bash test/regression.sh --<tier> --deck=<key>`, inspect, `--<tier> --accept --deck=<key>`)")])


def _git_head():
    rc, out, _ = run(["git", "-C", str(ROOT), "rev-parse", "HEAD"])
    return out.strip() if rc == 0 else ""


def gate_suite(deck_path):
    """Is this deck a regression case? BLOCKING (user directive, 2026-09-26).

    This was already reported -- as a *disclosure* buried in gate_claude_sweep's staleness note, and
    only when the sweep commit happened to differ from HEAD. A note nobody has to act on is exactly
    what got skipped, so it is promoted to a gate of its own with a sign-off-able finding key.

    A deck outside the suite has NO ground truth, so no engine change can ever be shown to have broken
    its play -- and both expensive stages (value leaf, mulligan table) are FITTED to that play.
    `valueleaf.sh run` and `mullgen.sh run` refuse outright; this gate is the earlier, cheaper warning
    at analysis time. Sign off with `suite:not_a_case` under '## Approved deferrals' if a deck is
    deliberately never going in the suite -- which is the user's call, not an agent's.
    """
    try:
        p = subprocess.run([sys.executable, str(ROOT / "scripts/suite_gate.py"),
                            "--require", str(deck_path)],
                           cwd=ROOT, capture_output=True, text=True)
    except OSError as e:
        return Gate("suite", ERROR, True, f"could not run suite_gate.py: {e}")
    if p.returncode == 0:
        return Gate("suite", PASS, True, p.stdout.strip().split("--")[0].strip() or "in the suite")
    stem = deck_stem(deck_path)
    return Gate("suite", FAIL, True, f"{stem} is NOT in test/regression_cases.sh",
                [("suite:not_a_case",
                  f"{stem} has no regression cases, so no ground truth tracks its play. The value "
                  f"leaf and mulligan profile are BLOCKED until it is added (cost rule <= 0.65x Hinata "
                  f"at shipped play settings: "
                  f"scripts/suite_gate.py --cost). See analyze-deck.md Stage 5j.")])


def gate_provider_policy(deck_path, profile):
    """Does the deck's provider implement every EXPECTED provider policy? BLOCKING (USER 2026-11-20).

    "The default should be searched and probably the analysis should be given a warning if we don't override the
    policy. The expectation is that we will override it and so this should be a red flag."
    (docs/design/provider-heuristic-required.md.) A deck holding a registered card (Acclaimed Contender, Nykthos
    Paragon, Genesis Wave, ...) whose provider has no policy for it PLAYS -- on the engine's searched default -- and the
    engine prints a `[provider-required] RED-FLAG` line. This gate makes that line a visible FAIL, one finding per card,
    so it cannot pass as a silent note. Signing a finding off (keeping the searched default) is the USER's call.
    """
    if not os.path.exists(BIN):
        return Gate("provider_policy", ERROR, True, f"missing {BIN} -- run ./build.sh first")
    stem = deck_stem(deck_path)
    job = {"name": stem.replace(" ", "_"), "deck": str(deck_path), "games": 1, "seed": 1, "depth": 1,
           "budget_ms": 10, "ignore_play_profile": True}
    if profile:
        job["profile"] = str(profile)
    man = ROOT / "logs" / "verify_deck" / f"{stem.replace(' ', '_')}.provider_policy.manifest.json"
    man.parent.mkdir(parents=True, exist_ok=True)
    man.write_text(json.dumps({"jobs": [job]}, indent=1))
    rc, out, err = run([BIN, "--batch", str(man)])
    lines = (out + err).splitlines()
    if rc != 0 and not any(l.startswith("[play]") for l in lines):
        return Gate("provider_policy", ERROR, True, f"routing batch failed (exit {rc}): {err.strip()[-300:]}")
    flagged = []
    for line in lines:
        m = re.match(r"\[provider-required\] RED-FLAG \S+ provider=(\w+): (.*?) -- ", line)
        if m and "RED-FLAG (unnamed)" not in line:
            prov = m.group(1)
            flagged = [(c.strip(), prov) for c in m.group(2).split("], ")]
    if not flagged:
        return Gate("provider_policy", PASS, True, "every expected provider policy is implemented (or none applies)")
    findings = []
    for card, prov in flagged:
        name = card.split(" [")[0]
        findings.append((f"provider_policy:{name}",
                         f"RED FLAG: {card}{']' if not card.endswith(']') else ''} -- provider {prov} has NO policy, "
                         f"so the ENGINE DEFAULT plays it (searched, or the owed fallback the engine's message names). Draft a provider policy (restrict / order the "
                         f"options) and measure it for the USER; see docs/design/provider-heuristic-required.md."))
    return Gate("provider_policy", FAIL, True,
                f"RED FLAG: {len(findings)} decision(s) with no deck provider policy", findings)


def gate_claude_sweep(deck_path):
    """workstream 4b (judgment half): an external-agent play sweep (analyze-deck 5d)
    is recorded under '## Claude-play sweep' or '## Codex-play sweep' with its actual
    driver identified (commit / seeds / flags).
    This gate enforces the record: absent -> disclosed SKIP (run it); >=1 unresolved flag
    -> blocking FAIL; clean -> PASS (staleness vs HEAD disclosed -- the live play_invariants
    gate + smoke digests track whether play changed, so the user re-runs when it does)."""
    driver = next((name for name in ("Claude-play sweep", "Codex-play sweep")
                   if _ledger_section(deck_path, name) is not None), None)
    sec = _ledger_section(deck_path, driver) if driver else None
    if sec is None:
        return Gate("claude_sweep", SKIP, True, "no external play sweep recorded",
                    disclose=["claude_sweep SKIPPED -- no '## Claude-play sweep' or "
                              "'## Codex-play sweep' section in "
                              f"{ledger_path(deck_path).relative_to(ROOT)}. Run an external-agent sweep "
                              "(.claude/skills/claude-play.md, analyze-deck 5d; use distinct seeds), "
                              "verify any flags against cards.json + the rules skill, "
                              "then record `commit:` / `seeds:` / `games:` / `flags: N unresolved` under "
                              "the matching heading. play_invariants (above) guards the protocol mechanically."])
    body = "\n".join(sec)
    mflags = re.search(r"flags:\s*(\d+)\s*unresolved", body, re.I)
    mcommit = re.search(r"commit:\s*`?([0-9a-f]{7,40})`?", body, re.I)
    commit = mcommit.group(1) if mcommit else ""
    head = _git_head()
    disclose = []
    if commit and head and not head.startswith(commit):
        # The staleness rationale used to read "play_invariants + smoke digests track play live",
        # which is only true for a deck the suite actually RUNS. For a deck that is not a
        # regression case, no digest watches it at all, and the sweep's age is therefore
        # unbounded -- saying otherwise overstates the coverage of a gate that just went green.
        stem = deck_stem(deck_path)
        cases = ROOT / "test/regression_cases.sh"
        in_suite = cases.exists() and stem.lower() in cases.read_text().lower()
        tracked = ("play_invariants + smoke digests track play live"
                   if in_suite else
                   f"NOTE: {stem} is NOT a regression case, so NO digest tracks its play -- nothing "
                   f"will tell you when this record goes stale. Re-run the sweep on judgement, or "
                   f"add the deck to the suite")
        disclose.append(f"claude_sweep recorded at commit {commit} (HEAD {head[:12]}); re-run if play "
                        f"changed since ({tracked}).")
    if mflags is None:
        return Gate("claude_sweep", SKIP, True, "sweep record present but flag count unparseable",
                    disclose=disclose + ["claude_sweep record found but no 'flags: N unresolved' line -- "
                                         "add one so the gate can enforce cleanliness."])
    unresolved_n = int(mflags.group(1))
    if unresolved_n > 0:
        return Gate("claude_sweep", FAIL, True, f"{unresolved_n} unresolved play flag(s)",
                    [("claude_sweep:unresolved", f"{unresolved_n} unresolved flag(s) in the recorded sweep")],
                    disclose)
    return Gate("claude_sweep", PASS, True, f"{driver} recorded, 0 unresolved flags", disclose=disclose)


# --------------------------------------------------------------------------- ledger
LEDGER_BEGIN = "<!-- verify_deck:begin (generated -- do not edit inside) -->"
LEDGER_END = "<!-- verify_deck:end -->"


def ledger_path(deck_path):
    """docs/design/analysis-<stem>.md for a shipping list (decks/<Name>/<stem>.cod), and
    docs/design/analysis-<stem>-<variant>.md for a VERSIONED list (decks/<Name>/<variant>/<stem>.cod).

    A variant's files are named after the PARENT stem (server.js listDecks, the engine's sidecar
    resolution), so a stem-keyed ledger made a candidate list read its parent's ledger: the
    claude_sweep gate passed on a sweep played on a DIFFERENT decklist, and the parent's sign-offs
    applied to cards the variant may not even hold. Same naming as the existing
    analysis-Kitty Equipment-v2-puresteel-hammer.md. (2026-10-22, SelesnyaLifegain v2.)"""
    p = Path(deck_path).resolve()
    stem = deck_stem(deck_path)
    decks = (ROOT / "decks").resolve()
    if p.parent.parent != decks and p.parent.parent.parent == decks:
        return ROOT / "docs/design" / f"analysis-{stem}-{p.parent.name}.md"
    return ROOT / "docs/design" / f"analysis-{stem}.md"


def read_approved(deck_path):
    """Keys under a user-owned '## Approved deferrals' section (outside the generated block)."""
    p = ledger_path(deck_path)
    if not p.exists():
        return set()
    text = p.read_text()
    # strip the generated block so an approval can never live inside it
    text = re.sub(re.escape(LEDGER_BEGIN) + r".*?" + re.escape(LEDGER_END), "", text, flags=re.S)
    approved = set()
    in_sec = False
    for ln in text.splitlines():
        if re.match(r"^##\s+Approved deferrals", ln, re.I):
            in_sec = True
            continue
        if in_sec and ln.startswith("## "):
            break
        if in_sec:
            m = re.match(r"^\s*[-*]\s*`?([a-z_]+:[^`\s].*?)`?\s*(?:--|—|:|$)", ln)
            if m:
                approved.add(m.group(1).strip().rstrip("` "))
    return approved


def apply_signoff(gates, approved):
    """Downgrade a blocking FAIL to DEFERRED iff every finding key is approved."""
    for g in gates:
        if g.status == FAIL and g.findings:
            if all(k in approved for k, _ in g.findings):
                g.status = DEFERRED
                g.disclose = list(g.disclose) + [f"{g.name} DEFERRED (user sign-off): {d}" for _, d in g.findings]


def write_ledger(deck_path, gates, approved, blocking_fail, cmdline):
    p = ledger_path(deck_path)
    today = datetime.date.today().isoformat()
    lines = [LEDGER_BEGIN,
             f"## Last verification ({today})",
             "",
             f"`{cmdline}` -> **{'FAIL' if blocking_fail else 'PASS'}**",
             "",
             "| Gate | Status | Blocking | Summary |",
             "|---|---|---|---|"]
    for g in gates:
        lines.append(f"| {g.name} | {g.status} | {'yes' if g.blocking else 'no'} | {g.summary} |")
    pending = [(k, d) for g in gates if g.status in (FAIL, ERROR) for (k, d) in (g.findings or [(f'{g.name}:*', g.summary)])
               if k not in approved]
    lines += ["", "### Pending user sign-off (block the gate until fixed OR approved below)"]
    if pending:
        lines.append("Add a key to `## Approved deferrals` to sign one off (only if it is a genuine, "
                     "understood deferral -- not a bug):")
        for k, d in pending:
            lines.append(f"- `{k}` -- {d}")
    else:
        lines.append("_none_ -- every blocking gate is green or already signed off.")
    disclosures = [d for g in gates for d in g.disclose]
    lines += ["", "### Stage 6a disclosure (deferrals + not-yet-built checks)"]
    lines += ([f"- {d}" for d in disclosures] or ["_none_"])
    lines += ["", LEDGER_END, ""]
    block = "\n".join(lines)

    if p.exists():
        text = p.read_text()
        if LEDGER_BEGIN in text and LEDGER_END in text:
            text = re.sub(re.escape(LEDGER_BEGIN) + r".*?" + re.escape(LEDGER_END), block.strip(), text, flags=re.S)
        else:
            text = text.rstrip() + "\n\n" + block
    else:
        text = (f"# Analysis ledger -- {deck_stem(deck_path)}\n\n"
                f"Per-deck onboarding verification record (workstream 3 spine). The generated block "
                f"below is overwritten by `verify_deck.py`; the **Approved deferrals** section is "
                f"yours to edit and is never touched by the tool.\n\n"
                f"## Approved deferrals\n\n"
                f"_Add `- \\`gate:key\\` -- why this is a genuine, understood deferral (not a bug)` "
                f"lines here to sign off a pending item. Requires explicit user judgement._\n\n"
                + block)
    p.write_text(text)
    return p


# --------------------------------------------------------------------------- main
def main():
    ap = argparse.ArgumentParser(description="Deck-onboarding enforcement spine (workstream 3).")
    ap.add_argument("deck", help="Path to the .cod/.txt decklist")
    ap.add_argument("--profile", default=None, help="profile.json (default: auto-detect sibling)")
    ap.add_argument("--seeds", default="7001 8001",
                    help="mismatch-harness seed BASES (space-separated); each covers base..base+games-1, "
                         "so bases must be at least --games apart")
    ap.add_argument("--games", type=int, default=60, help="games per mismatch-harness seed")
    ap.add_argument("--no-network", action="store_true", help="skip the Scryfall cost audit")
    ap.add_argument("--no-sweep", action="store_true", help="skip runtime gates (viewer sweep, mismatch)")
    ap.add_argument("--write-ledger", action="store_true", help="write docs/design/analysis-<deck>.md")
    ap.add_argument("--json", action="store_true", help="machine-readable summary to stdout")
    args = ap.parse_args()

    deck = args.deck
    if not Path(deck).exists():
        print(f"ERROR: deck not found: {deck}", file=sys.stderr)
        return 2
    profile = args.profile
    if profile is None:
        cand = Path(deck).with_suffix("").parent / (Path(deck).stem + ".profile.json")
        profile = str(cand) if cand.exists() else None
    seeds = [int(s) for s in args.seeds.split()]

    gates = [
        gate_coverage(deck),
        gate_card_costs(deck, args.no_network),
        gate_card_fields(),
        gate_clause_ledger(),
        gate_regression_tiers(deck),
        gate_viewer(deck, profile, args.no_sweep),
        gate_viewer_wiring(deck),
        gate_mismatch(deck, profile, seeds, args.games, args.no_sweep),
        gate_play_invariants(deck, profile, seeds, args.games, args.no_sweep),
        gate_claude_sweep(deck),
        gate_suite(deck),
        gate_provider_policy(deck, profile),
    ]

    approved = read_approved(deck)
    apply_signoff(gates, approved)
    blocking_fail = any(g.blocking and g.status in (FAIL, ERROR) for g in gates)

    icon = {PASS: "PASS ", FAIL: "FAIL ", SKIP: "SKIP ", DEFERRED: "DEFER", ERROR: "ERROR"}
    print(f"\n=== verify_deck: {deck_stem(deck)} ===")
    for g in gates:
        print(f"  [{icon[g.status]}] {g.name:<14} {g.summary}")
        for k, d in g.findings:
            mark = "signed-off" if k in approved else "PENDING"
            print(f"            - ({mark}) {d}")

    disclosures = [d for g in gates for d in g.disclose]
    if disclosures:
        print("\n--- Stage 6a disclosure (deferrals + not-yet-built checks) ---")
        for d in disclosures:
            print(f"  * {d}")

    if args.write_ledger:
        cmdline = "verify_deck.py " + " ".join([deck] + [a for a in sys.argv[1:] if a != deck])
        p = write_ledger(deck, gates, approved, blocking_fail, cmdline)
        print(f"\nledger written: {p.relative_to(ROOT)}")

    print("\n" + ("GATE FAIL: fix the pending items above, or sign each off in the ledger's "
                  "'## Approved deferrals'." if blocking_fail
                  else "GATE PASS: every blocking check is green or signed off."))

    if args.json:
        print(json.dumps({"deck": deck_stem(deck), "pass": not blocking_fail,
                          "gates": [{"name": g.name, "status": g.status, "blocking": g.blocking,
                                     "summary": g.summary,
                                     "findings": [{"key": k, "detail": d} for k, d in g.findings]}
                                    for g in gates]}, indent=2))
    return 1 if blocking_fail else 0


if __name__ == "__main__":
    sys.exit(main())
