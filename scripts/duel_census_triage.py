#!/usr/bin/env python3
"""JUDGE a duel census move: is each changed game a regression? (docs/design/duel-census-tier.md sections 5-7).

USER X-3 (2026-12-26): detect a change in how a deck played, then decide whether it is good or bad, "primarily ... by
playing against an old version, mostly looking for regressions where the new version went win -> loss and analyzing
why that happened ... asking the user to weigh in is very very rare." X-3b: EVERY behaviour-changed game gets an
inference verdict (likely regression / likely improvement / neutral / unclear), not only the win -> loss ones; the
per-game verdicts are the main signal, the win-rate delta supporting evidence. Many games moved: group them by the
first diverging decision and judge one or two representatives per group.

  duel_census_triage.py packets [--out D] [--steps N]
      For every game that moved between the ground truth and the last tier run: the FIRST DIVERGENT STEP of the two
      duel traces (old = the accepted run's, new = the last run's), who made it, the board just before it, both lines
      for the next steps, and the search's own "why" lines. Writes D/packets/<job>.md, D/groups.json, D/INDEX.md
      (win -> loss games first, then other result changes, then play-only moves) and D/FANOUT.md (the agent batches).
  duel_census_triage.py judge-manifest [--out D] [--second-set N] [--lever JSON]
      The OLD-VS-NEW games for the moved games, as manifests + a run script for the PARENT (a big job):
        binary mode (default): two pooled batches. Main = NEW binary: NO (new A vs OLD B, side B in an opponent server
        running the accepted binary: duel "opponent_bin") and NN (new vs new over the same split route: the route's
        identity control against the census game). Main = OLD binary: ON (old A vs NEW B) and OO (old vs old, the control
        against the ground truth). Both seats of every moved game, plus N extra deals per moved pairing (the second seed
        set), plus each result-changed game ISOLATED (alone, one thread) on the new binary.
        lever mode (--lever '{"MTG_X": true}'): ONE in-process batch on the current binary; the lever goes on side A
        (job "flags") and/or side B (duel "b_flags") per arm -- never a top-level b_flags.
  duel_census_triage.py classify [--out D]
      After the parent ran judge-manifest's script: per moved game and deck, the machine evidence (isolated replay,
      route identity, new-vs-old against old-vs-old in both seats, the second-set rates) and a provisional class:
      PHANTOM / ROUTE-GAP / OWN-PLAY / OPPONENT-SIDE / VARIANCE-LIKELY / NO-JUDGE-GAMES for a lost win;
      RESULT-BETTER / RESULT-SAME / NEEDS-JUDGE otherwise. The inference judge (an Opus
      agent per FANOUT batch) reads it with the packets and gives the final verdict.
"""
import argparse
import collections
import datetime
import json
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
import duel_census as dc  # noqa: E402

VOLATILE = {"why", "boards", "seq", "text"}


# ---------------------------------------------------------------- traces and the first divergence
def trace_path(trace_dir, job, gi):
    return Path(trace_dir) / f"{job}_gi{gi}_duel.json"


def load_trace(trace_dir, job, gi):
    p = trace_path(trace_dir, job, gi)
    return json.loads(p.read_text()) if p.exists() else None


def step_key(step):
    """A step's content without the volatile parts (search stats, boards, sequence numbers, prose)."""
    return json.dumps({k: v for k, v in step.items() if k not in VOLATILE}, sort_keys=True)


def first_divergence(old_steps, new_steps):
    """Index of the first step whose content differs (len of the shorter when one is a prefix); None = identical."""
    n = min(len(old_steps), len(new_steps))
    for i in range(n):
        if step_key(old_steps[i]) != step_key(new_steps[i]):
            return i
    return None if len(old_steps) == len(new_steps) else n


def describe(step):
    if step is None:
        return "(game over)"
    a = step.get("action") or {}
    what = a.get("cardName") or a.get("type") or ""
    extra = []
    for k in ("ability", "targets", "manaPaid", "kept", "bottomed", "source", "attackers", "blocks"):
        if k in a:
            extra.append(f"{k}={json.dumps(a[k], separators=(',', ':'))[:160]}")
    if "lookedAt" in a:
        extra.append("lookedAt=" + ",".join(f"{c.get('card')}:{c.get('cardName')}" for c in a["lookedAt"]))
    if "text" in step:
        extra.append(step["text"][:200])
    return (f"r{step.get('round')} {step.get('actor')}/{step.get('active') or '-'} {step.get('phase')} "
            f"{step.get('kind')} {what} {' '.join(extra)}").strip()


def board_text(step):
    """The board recorded with a step (both sides): life, hand, battlefield, graveyard size, library size."""
    if step is None or "boards" not in step:
        return "(no board recorded)"
    out = []
    for side, b in sorted(step["boards"].items()):
        names = lambda zone: ", ".join(c.get("cardName", "?") for c in b.get(zone, [])) or "-"
        out.append(f"{side}: life {b.get('life')} library {b.get('library')}"
                   f"{' (on the play)' if b.get('onPlay') else ''}\n"
                   f"   hand: {names('hand')}\n   battlefield: {names('battlefield')}\n"
                   f"   graveyard: {len(b.get('graveyard', []))}  exile: {len(b.get('exile', []))}")
    return "\n".join(out)


def is_decision(step):
    return step is not None and step.get("kind") not in ("DRAW", "TURN", "END_TURN", "GAME_OVER")


def divergence_info(old_tr, new_tr):
    os_, ns = old_tr["steps"], new_tr["steps"]
    i = first_divergence(os_, ns)
    if i is None:
        return {"index": None}
    o = os_[i] if i < len(os_) else None
    n = ns[i] if i < len(ns) else None
    ref = o or n
    before = next((os_[k] for k in range(i - 1, -1, -1) if "boards" in os_[k]), None)   # the last recorded board
    info = {"index": i, "old": o, "new": n, "before": before,
            "actor": ref.get("actor"), "round": ref.get("round"), "phase": ref.get("phase"),
            "kind_old": o.get("kind") if o else None, "kind_new": n.get("kind") if n else None,
            "card_old": (o.get("action") or {}).get("cardName") if o else None,
            "card_new": (n.get("action") or {}).get("cardName") if n else None}
    # A DRAW that differs is not a decision: an earlier, unlogged event (a shuffle, a library order) diverged. Say so.
    info["hidden_cause"] = not (is_decision(o) or is_decision(n))
    return info


def group_key(job, info, trans):
    a, b, _ = dc.sides(job)
    actor = info.get("actor")
    deck = a if actor == "A" else b if actor == "B" else "?"
    pairing = "/".join(sorted((a, b)))
    return (f"{pairing}|{deck}|{info.get('phase')}|{info.get('kind_old')}:{info.get('card_old')}"
            f"->{info.get('kind_new')}:{info.get('card_new')}")


def lines_from(steps, i, n):
    return [describe(s) for s in steps[i:i + n]]


def why_of(step, limit=6):
    if not step or not step.get("why"):
        return []
    return [w[:300] for w in step["why"][:limit]]


def packet(job, old_rec, new_rec, info, old_tr, new_tr, steps):
    a, b, deal = dc.sides(job)
    tr = dc.transitions({job: old_rec}, {job: new_rec}, [job])
    on_play = "A" if new_rec.get("a_play") == "1" else "B"
    L = [f"# {job}", "",
         f"- pairing: A = {a}, B = {b}, deal {deal}; {on_play} on the play",
         f"- results: " + "; ".join(f"{t['deck']} ({t['seat']}) {t['old']} -> {t['new']} "
                                    f"(round {t['old_round']} -> {t['new_round']})" for t in tr),
         f"- digests: A {old_rec.get('a_digest')} -> {new_rec.get('a_digest')}, "
         f"B {old_rec.get('b_digest')} -> {new_rec.get('b_digest')}"]
    if info.get("index") is None:
        L += ["", "Traces identical step by step: the move is in something the replay record does not show (a response",
              "record, a library order). Compare the per-side action lines (<job>_gi<gi>_A.txt / _B.txt)."]
        return "\n".join(L) + "\n"
    i = info["index"]
    actor = info["actor"]
    deck = a if actor == "A" else b
    L += ["", f"## First divergence: step {i}, round {info['round']}, {info['phase']}, made by {actor} ({deck})"
               + ("  [NOT A DECISION: an earlier unlogged event diverged]" if info["hidden_cause"] else ""),
          f"- OLD: {describe(info['old'])}", f"- NEW: {describe(info['new'])}", "",
          "## Board just before the divergence (old game; identical in the new one up to here)", "```",
          board_text(info["before"]), "```", "",
          "## The search's reasons at the divergent step", "OLD:"]
    L += [f"    {w}" for w in why_of(info["old"])] or ["    -"]
    L += ["NEW:"]
    L += [f"    {w}" for w in why_of(info["new"])] or ["    -"]
    L += ["", f"## OLD line from the divergence ({steps} steps)"]
    L += [f"    {x}" for x in lines_from(old_tr["steps"], i, steps)]
    L += ["", f"## NEW line from the divergence ({steps} steps)"]
    L += [f"    {x}" for x in lines_from(new_tr["steps"], i, steps)]
    L += ["", "## Final boards", "OLD:", "```", board_text(old_tr["steps"][-1]), "```", "NEW:", "```",
          board_text(new_tr["steps"][-1]), "```"]
    return "\n".join(L) + "\n"


def moved_games():
    if not dc.RESULTS.exists() or not dc.GT.exists():
        raise SystemExit("need test/results/duel_census.json (a tier run) and test/duel_census_gt.json (accepted GT)")
    old = json.loads(dc.GT.read_text())["games"]
    new = json.loads(dc.RESULTS.read_text())["games"]
    return old, new, dc.changed(old, new)


def gi_of(job):
    spec = dc.load_spec()
    return spec["game_index_base"] + dc.sides(job)[2]


def priority(old, new, job):
    tr = dc.transitions(old, new, [job])
    if any(t["old"] == "W" and t["new"] != "W" for t in tr):
        return 0   # a win lost (win -> loss / no result): first
    if any(t["result_changed"] for t in tr):
        return 1
    return 2


def default_out():
    return dc.REPORT_DIR / "triage" / datetime.datetime.utcnow().strftime("%Y%m%dT%H%M%SZ")


def cmd_packets(args):
    old, new, moved = moved_games()
    out = Path(args.out) if args.out else default_out()
    (out / "packets").mkdir(parents=True, exist_ok=True)
    old_trace = Path(args.old_trace or dc.baseline_dir() / "trace")
    new_trace = Path(args.new_trace or dc.RUN_DIR / "trace")
    groups = collections.defaultdict(list)
    rows = []
    for job in sorted(moved, key=lambda j: (priority(old, new, j), j)):
        if job not in old or job not in new:
            rows.append((job, "missing on one side", None))
            continue
        gi = gi_of(job)
        ot, nt = load_trace(old_trace, job, gi), load_trace(new_trace, job, gi)
        if ot is None or nt is None:
            rows.append((job, f"trace missing ({'old' if ot is None else 'new'})", None))
            continue
        info = divergence_info(ot, nt)
        key = group_key(job, info, None)
        groups[key].append(job)
        (out / "packets" / f"{job}.md").write_text(packet(job, old[job], new[job], info, ot, nt, args.steps))
        rows.append((job, key, priority(old, new, job)))
    (out / "groups.json").write_text(json.dumps(groups, indent=1, sort_keys=True) + "\n")
    label = {0: "WIN LOST", 1: "result changed", 2: "play only", None: "no packet"}
    idx = ["# Duel census triage: moved games", "", f"GT: {dc.GT.relative_to(ROOT)}  new: {dc.RESULTS.relative_to(ROOT)}",
           f"moved: {len(moved)}; groups (by first divergent decision): {len(groups)}", "",
           "| priority | game | first divergence group |", "|---|---|---|"]
    idx += [f"| {label[p]} | {j} | {k} |" for j, k, p in rows]
    (out / "INDEX.md").write_text("\n".join(idx) + "\n")
    (out / "FANOUT.md").write_text(fanout_plan(groups, old, new, args.batch))
    print(f"{len(moved)} moved games, {len(groups)} divergence groups -> {out}")
    return 0


def fanout_plan(groups, old, new, batch):
    """One agent per batch of packets (never one per game). Win -> loss first. A group of more than two games: its
    one or two representatives are judged and the group size reported (USER X-3b addendum)."""
    reps = []
    for key, jobs in sorted(groups.items()):
        jobs = sorted(jobs, key=lambda j: (priority(old, new, j), j))
        take = jobs if len(jobs) <= 2 else jobs[:2]
        for j in take:
            reps.append((priority(old, new, j), j, key, len(jobs)))
    reps.sort()
    batches = [reps[i:i + batch] for i in range(0, len(reps), batch)]
    L = ["# Fan-out plan (inference verdicts, USER X-3b)", "",
         "One Opus agent per batch. Each agent reads docs/design/duel-census-tier.md section 6 (the verdict protocol),",
         "the deck cards in src/cards/data/cards.json (never card recall), each packet, and -- when the judge games ran --",
         "classify.md. Per game it returns: verdict (likely regression / likely improvement / neutral / unclear), class",
         "(our defect / opponent responding wrongly / clairvoyant line / variance), the mechanism (the first divergent",
         "decision, what each side did, why one line is worse) and, for a group representative, whether it speaks for",
         "the whole group.", ""]
    for n, b in enumerate(batches, 1):
        L.append(f"## Batch {n}")
        for p, j, key, size in b:
            L.append(f"- packets/{j}.md  (group size {size}: {key})")
        L.append("")
    return "\n".join(L)


# ---------------------------------------------------------------- old-vs-new judge games
def split_side(job_side_deck, root):
    return str(Path(root) / job_side_deck)


def judge_jobs(spec, moved, second_set, mode, lever, new_root, old_root, new_bin, old_bin, new_cards, old_cards,
               cross=True):
    """(new_main_jobs, old_main_jobs). Arms: NO, NN (main NEW), ON, OO (main OLD) in binary mode; all four in one
    in-process batch in lever mode (returned as new_main_jobs). cross=False (the two builds speak different duel wire
    protocols) drops the cross-build arms NO / ON: only the same-build controls NN / OO are played."""
    pairs_deals = collections.OrderedDict()
    for job in moved:
        a, b, d = dc.sides(job)
        if a is None:
            continue
        pairs_deals.setdefault((a, b, d), True)
        pairs_deals.setdefault((b, a, d), True)   # both seats of the moved deal
        for k in range(second_set):               # the second seed set: fresh deals of the same pairing, both seats
            nd = 500 + d * 16 + k
            pairs_deals.setdefault((a, b, nd), True)
            pairs_deals.setdefault((b, a, nd), True)
    new_main, old_main = [], []
    for (a, b, d) in pairs_deals:
        if mode == "lever":
            # Explicit values on BOTH sides of every arm: NEW = the lever as given, OLD = its negation, so the arms do
            # not depend on the binary's defaults (the census run may already carry the change as its default).
            neg = {k: (not v) if isinstance(v, bool) else v for k, v in lever.items()}
            for arm, fa, fb in (("NO", lever, neg), ("ON", neg, lever), ("NN", lever, lever), ("OO", neg, neg)):
                j = dc.make_job(spec, a, b, d)
                j["name"] += f"__{arm}"
                if fa:
                    j["flags"] = dict(fa)
                if fb:
                    j["duel"]["b_flags"] = dict(fb)   # INSIDE the duel object (a top-level b_flags is ignored)
                new_main.append(j)
            continue
        for arm, main_root, server_root, server_bin, server_cards, bucket in (
                ("NO", new_root, old_root, old_bin, old_cards, new_main),
                ("NN", new_root, new_root, new_bin, new_cards, new_main),
                ("ON", old_root, new_root, new_bin, new_cards, old_main),
                ("OO", old_root, old_root, old_bin, old_cards, old_main)):
            if not cross and arm in ("NO", "ON"):
                continue
            j = dc.make_job(spec, a, b, d, deck_root=main_root)
            j["name"] += f"__{arm}"
            sb = spec["decks"][b]
            j["duel"].update({"proc": "split", "opponent_bin": str(server_bin), "opponent_cards_json": str(server_cards),
                              "deck": str(Path(server_root) / sb["deck"]),
                              "profile": str(Path(server_root) / sb["profile"])})
            bucket.append(j)
    return new_main, old_main


def cmd_judge_manifest(args):
    spec = dc.load_spec()
    old, new, moved = moved_games()
    out = Path(args.out) if args.out else default_out()
    out.mkdir(parents=True, exist_ok=True)
    scratch = dc.ROOT / "build" / "duel_census" / "judge" / out.name   # batch output on the build volume
    lever = json.loads(args.lever) if args.lever else None
    new_in = dc.RUN_DIR / "inputs"
    old_in = dc.baseline_dir() / "inputs"
    for p in (new_in / "mtg", old_in / "mtg"):
        if not p.exists():
            raise SystemExit(f"missing {p}: the tier run / the accepted baseline snapshot")
    mode = "lever" if lever else "binary"
    # THE WIRE CHECK: the cross-build arms put one build's side B behind the other build's driver. They are only
    # meaningful when both speak the same duel wire protocol (`mtg --version` "protocol"); the opponent server's hello
    # is checked again by the engine at spawn (BatchRunner OpponentServer), which fails those games loudly.
    wire_new = dc.wire_protocol(new_in / "mtg")
    wire_old = dc.wire_protocol(old_in / "mtg")
    cross = mode == "lever" or (wire_new is not None and wire_new == wire_old)
    new_jobs, old_jobs = judge_jobs(spec, moved, args.second_set, mode, lever, new_in, old_in, new_in / "mtg",
                                    old_in / "mtg", new_in / "src/cards/data/cards.json",
                                    old_in / "src/cards/data/cards.json", cross=cross)
    result_changed = [j for j in moved if priority(old, new, j) < 2]
    iso = []
    for job in result_changed:
        a, b, d = dc.sides(job)
        j = dc.make_job(spec, a, b, d, deck_root=new_in)
        j["name"] += "__ISO"
        iso.append(j)
    old_ok = b"opponent_bin" in (old_in / "mtg").read_bytes()
    (out / "judge_new.json").write_text(json.dumps({"jobs": new_jobs}, indent=1) + "\n")
    if old_jobs:
        (out / "judge_old.json").write_text(json.dumps({"jobs": old_jobs}, indent=1) + "\n")
    for j in iso:
        (out / f"iso_{j['name']}.json").write_text(json.dumps({"jobs": [j]}, indent=1) + "\n")
    sh = ["#!/bin/bash", "# Old-vs-new judge games (scripts/duel_census_triage.py judge-manifest). A BIG job: run it under the",
          "# box lock, one big run at a time. Each batch is ONE pooled run; the isolated replays are single-thread lane jobs.",
          "set -u", f"S={scratch}", "mkdir -p \"$S\"", f"cd {ROOT}",
          "T=$(nproc)",
          f"\"{new_in}/mtg\" --batch \"{out}/judge_new.json\" --threads \"$T\" --cards-json \"{new_in}/src/cards/data/cards.json\" "
          f"--game-log-dir \"$S/new_logs\" --game-trace-dir \"$S/new_trace\" > \"$S/new.out\" 2> \"$S/new.err\"",
          "echo \"rc=$?\" > \"$S/new.DONE\""]
    if old_jobs and old_ok:
        sh += [f"\"{old_in}/mtg\" --batch \"{out}/judge_old.json\" --threads \"$T\" --cards-json \"{old_in}/src/cards/data/cards.json\" "
               f"--game-log-dir \"$S/old_logs\" --game-trace-dir \"$S/old_trace\" > \"$S/old.out\" 2> \"$S/old.err\"",
               "echo \"rc=$?\" > \"$S/old.DONE\""]
    for j in iso:
        sh += [f"\"{new_in}/mtg\" --batch \"{out}/iso_{j['name']}.json\" --threads 1 --cards-json \"{new_in}/src/cards/data/cards.json\" "
               f"--game-log-dir \"$S/iso_logs\" --game-trace-dir \"$S/iso_trace\" >> \"$S/iso.out\" 2>> \"$S/iso.err\""]
    sh += ["echo done > \"$S/JUDGE.DONE\""]
    (out / "run_judge.sh").write_text("\n".join(sh) + "\n")
    meta = {"mode": mode, "lever": lever, "scratch": str(scratch), "moved": moved, "second_set": args.second_set,
            "old_main_supported": old_ok, "wire_new": wire_new, "wire_old": wire_old, "cross_arms": cross,
            "baseline": str(old_in.parent)}
    (out / "judge_meta.json").write_text(json.dumps(meta, indent=1) + "\n")
    print(f"{mode} mode: {len(new_jobs)} main-NEW jobs, {len(old_jobs)} main-OLD jobs, {len(iso)} isolated -> {out}")
    if old_jobs and not old_ok:
        print("WARNING: the accepted binary predates duel opponent_bin: the ON / OO arms cannot run (seat B of the "
              "new deck is missing); judge from NO / NN and the GT only, and say so in the report")
    if not cross:
        print(f"WARNING: duel wire protocol differs (new {wire_new}, old {wire_old}): the cross-build arms NO / ON are "
              "NOT played; every lost win classifies as ROUTE-GAP and is judged from its packet alone")
    print(f"parent runs: bash {out}/run_judge.sh   (DONE marker {scratch}/JUDGE.DONE)")
    return 0


# ---------------------------------------------------------------- classification
def arm_rows(err_path):
    rows = {}
    for job, r in dc.parse_duel_lines(err_path).items():
        if len(r) == 1:
            rows[job] = r[0]
    return rows


def result_for(row, deck_seat):
    if row is None:
        return None
    return dc.outcome_for({"winner": row.get("winner")}, deck_seat)


def classify_game(job, old, new, arms, iso, split_gaps, cross=True):
    """Machine evidence for one moved game, per deck whose result changed (or each deck for a play-only move)."""
    a, b, d = dc.sides(job)
    out = []
    iso_row = iso.get(job + "__ISO")
    phantom = iso_row is not None and (iso_row.get("a_digest"), iso_row.get("b_digest")) != (
        new[job].get("a_digest"), new[job].get("b_digest"))
    nn = arms.get(f"{job}__NN")
    route_gap = nn is not None and (nn.get("a_digest"), nn.get("b_digest")) != (new[job].get("a_digest"),
                                                                                 new[job].get("b_digest"))
    # The old build's twin: OO over the split must reproduce the ground truth's in-process game.
    oo_row = arms.get(f"{job}__OO")
    route_gap = route_gap or (oo_row is not None and (oo_row.get("a_digest"), oo_row.get("b_digest"))
                              != (old[job].get("a_digest"), old[job].get("b_digest")))
    for deck, seat in ((a, "A"), (b, "B")):
        t = dc.transitions(old, new, [job])
        mine = [x for x in t if x["deck"] == deck][0]
        # The new deck against the OLD opponent, in this game's seat: NO when the deck is A, ON when it is B.
        vs_old = arms.get(f"{job}__{'NO' if seat == 'A' else 'ON'}")
        oo = arms.get(f"{job}__OO")
        r_vs_old, r_oo = result_for(vs_old, seat), result_for(oo, seat)
        # Second set: this deck's wins with the new engine vs the old opponent against old vs old, both seats.
        ss_new = ss_old = ss_n = 0
        for name, row in arms.items():
            m = re.fullmatch(r"DCT__([^_]+)__([^_]+)__(\d+)__(NO|ON|OO|NN)", name)
            if not m or int(m[3]) < 500 or {m[1], m[2]} != {a, b}:
                continue
            s = "A" if m[1] == deck else "B"
            if m[4] == ("NO" if s == "A" else "ON"):
                ss_new += result_for(row, s) == "W"
                ss_n += 1
            elif m[4] == "OO":
                ss_old += result_for(row, s) == "W"
        lost_win = mine["old"] == "W" and mine["new"] != "W"
        if phantom:
            cls = "PHANTOM"
        elif not lost_win:
            # Not a lost win: the result says nothing against the change, but USER X-3b still wants the inference
            # verdict on the behaviour change (RESULT-SAME = a play-only move).
            cls = ("RESULT-BETTER" if mine["new"] == "W" and mine["old"] != "W"
                   else "RESULT-SAME" if mine["old"] == mine["new"] else "NEEDS-JUDGE")
        elif route_gap or job in split_gaps or not cross:
            cls = "ROUTE-GAP"
        elif r_vs_old is None or r_oo is None:
            cls = "NO-JUDGE-GAMES"
        else:
            if r_vs_old != "W" and r_oo == "W":
                cls = "OWN-PLAY" if ss_new < ss_old or ss_n == 0 else "OWN-PLAY?VARIANCE-LIKELY"
            elif r_vs_old == "W":
                cls = "OPPONENT-SIDE"   # the deck's new play still beats the old opponent: the opponent's side moved
            else:
                cls = "VARIANCE-LIKELY"
        out.append({"job": job, "deck": deck, "seat": seat, "census": f"{mine['old']}->{mine['new']}",
                    "new_vs_old_opp": r_vs_old, "old_vs_old": r_oo, "phantom": phantom, "route_gap": route_gap,
                    "second_set": f"{ss_new}/{ss_n} new-vs-old vs {ss_old}/{ss_n} old-vs-old", "class": cls})
    return out


def cmd_classify(args):
    out = Path(args.out)
    meta = json.loads((out / "judge_meta.json").read_text())
    scratch = Path(meta["scratch"])
    old, new, moved = moved_games()
    arms = {}
    gaps = set()
    for part in ("new", "old"):
        err = scratch / f"{part}.err"
        arms.update(arm_rows(err))
        if err.exists():
            for line in open(err, errors="replace"):
                m = re.match(r"\[duel-split\] job=(\S+) gi=\d+ gaps=([1-9]\d*)", line)
                if m:
                    gaps.add(m[1].rsplit("__", 1)[0])
    iso = arm_rows(scratch / "iso.err")
    rows = []
    for job in sorted(moved, key=lambda j: (priority(old, new, j), j)):
        if job in old and job in new:
            rows += classify_game(job, old, new, arms, iso, gaps, cross=meta.get("cross_arms", True))
    L = ["# Machine classification of the moved games (provisional; the inference verdict is final)", "",
         "| game | deck | seat | census | new vs OLD opp | old vs old | second set | phantom | route gap | class |",
         "|---|---|---|---|---|---|---|---|---|---|"]
    L += [f"| {r['job']} | {r['deck']} | {r['seat']} | {r['census']} | {r['new_vs_old_opp']} | {r['old_vs_old']} | "
          f"{r['second_set']} | {r['phantom']} | {r['route_gap']} | {r['class']} |" for r in rows]
    counts = collections.Counter((r["deck"], r["class"]) for r in rows)
    L += ["", "## Counts per deck and class", ""] + [f"- {d}: {c} = {n}" for (d, c), n in sorted(counts.items())]
    (out / "classify.md").write_text("\n".join(L) + "\n")
    (out / "classify.json").write_text(json.dumps(rows, indent=1) + "\n")
    print("\n".join(L))
    return 0


# ---------------------------------------------------------------- the route identity (is the split faithful?)
def route_jobs(spec, deals, root, binary, cards, foreign=None, foreign_n=0):
    """THE ROUTE CHECK: deal(s) `deals` of every tier pairing over the split, side B's server named EXPLICITLY as this
    same binary (`opponent_bin`, so the foreign-server path and its hello check run): arm NN, which must reproduce the
    tier's in-process game exactly (winner, round, both digests, both response digests). `foreign` = (bin, cards,
    deck_root): arm FX for the first `foreign_n` NN games, side B in another build's server, which must complete with
    no gap when the two builds speak the same wire version (and be REFUSED, every game a gap, when they do not)."""
    jobs = []
    for a, b in dc.ordered_pairs(spec):
        for d in deals:
            j = dc.make_job(spec, a, b, d, deck_root=root)
            j["name"] += "__NN"
            j["duel"].update({"proc": "split", "opponent_bin": str(binary), "opponent_cards_json": str(cards)})
            jobs.append(j)
    if foreign:
        fbin, fcards, froot = foreign
        for j in [x for x in jobs][:foreign_n]:
            a, b, d = dc.sides(j["name"].rsplit("__", 1)[0])
            f = dc.make_job(spec, a, b, d, deck_root=root)
            f["name"] += "__FX"
            sb = spec["decks"][b]
            f["duel"].update({"proc": "split", "opponent_bin": str(fbin), "opponent_cards_json": str(fcards),
                              "deck": str(Path(froot) / sb["deck"]), "profile": str(Path(froot) / sb["profile"])})
            jobs.append(f)
    return jobs


def cmd_route_check(args):
    spec = dc.load_spec()
    run_in = dc.RUN_DIR / "inputs"
    if not (run_in / "mtg").exists():
        raise SystemExit(f"missing {run_in}/mtg: run the tier first (the route check compares with its games)")
    out = Path(args.out) if args.out else dc.REPORT_DIR / "route" / datetime.datetime.utcnow().strftime("%Y%m%dT%H%M%SZ")
    out.mkdir(parents=True, exist_ok=True)
    scratch = dc.ROOT / "build" / "duel_census" / "route" / out.name
    deals = [int(x) for x in args.deals.split(",")]
    cards = run_in / "src/cards/data/cards.json"
    foreign = None
    if args.foreign_bin:
        foreign = (Path(args.foreign_bin).resolve(), Path(args.foreign_cards).resolve(), Path(args.foreign_root).resolve())
    jobs = route_jobs(spec, deals, run_in, run_in / "mtg", cards, foreign, args.foreign_n)
    (out / "route.json").write_text(json.dumps({"jobs": jobs}, indent=1) + "\n")
    meta = {"deals": deals, "scratch": str(scratch), "run_dir": str(dc.RUN_DIR),
            "wire_new": dc.wire_protocol(run_in / "mtg"),
            "foreign": [str(x) for x in foreign] if foreign else None,
            "wire_foreign": dc.wire_protocol(foreign[0]) if foreign else None}
    (out / "route_meta.json").write_text(json.dumps(meta, indent=1) + "\n")
    threads = f'"{args.threads}"' if args.threads else '"$(nproc)"'
    sh = ["#!/bin/bash", "# The split route's identity check (scripts/duel_census_triage.py route-check).", "set -u",
          f"S={scratch}", "mkdir -p \"$S\"", f"cd {ROOT}",
          f"\"{run_in}/mtg\" --batch \"{out}/route.json\" --threads {threads} --cards-json \"{cards}\" "
          f"--game-log-dir \"$S/logs\" --game-trace-dir \"$S/trace\" > \"$S/route.out\" 2> \"$S/route.err\"",
          "echo \"rc=$?\" > \"$S/ROUTE.DONE\""]
    (out / "run_route.sh").write_text("\n".join(sh) + "\n")
    print(f"{len(jobs)} route-check games -> {out}; wire new={meta['wire_new']} foreign={meta['wire_foreign']}")
    print(f"run: bash {out}/run_route.sh   (DONE marker {scratch}/ROUTE.DONE); then: route-report --out {out}")
    return 0


def route_compare(tier, rows, split_lines):
    """Per route game: NN against the tier's in-process game; FX: completed without a gap or refused."""
    keys = ("winner", "round", "a_digest", "b_digest", "a_rdigest", "b_rdigest")
    res = {"nn_same": [], "nn_diff": [], "nn_missing": [], "fx_ok": [], "fx_gap": [], "fx_missing": []}
    for name, row in sorted(rows.items()):
        base, arm = name.rsplit("__", 1)
        gap = split_lines.get(name, 0)
        if arm == "NN":
            t = tier.get(base)
            if t is None:
                res["nn_missing"].append(name)
            elif gap or any(str(t.get(k)) != str(row.get(k)) for k in keys):
                res["nn_diff"].append((name, gap, {k: (t.get(k), row.get(k)) for k in keys
                                                   if str(t.get(k)) != str(row.get(k))}))
            else:
                res["nn_same"].append(name)
        elif arm == "FX":
            (res["fx_gap"] if gap else res["fx_ok"]).append(name)
    return res


def cmd_route_report(args):
    out = Path(args.out)
    meta = json.loads((out / "route_meta.json").read_text())
    jobs = [j["name"] for j in json.loads((out / "route.json").read_text())["jobs"]]
    err = Path(meta["scratch"]) / "route.err"
    tier = json.loads(dc.RESULTS.read_text())["games"]
    raw = dc.parse_duel_lines(err)
    rows = {}
    for j in jobs:
        r = raw.get(j, [])
        if len(r) == 1:
            rows[j] = dict(r[0])
            rows[j]["round"] = int(rows[j].get("round", 0))
    gaps, refused = {}, []
    if err.exists():
        for line in open(err, errors="replace"):
            m = re.match(r"\[duel-split\] job=(\S+) gi=\d+ gaps=(\d+)", line)
            if m:
                gaps[m[1]] = max(gaps.get(m[1], 0), int(m[2]))
            if line.startswith("[duel-split] REFUSED"):
                refused.append(line.strip())
    res = route_compare(tier, rows, gaps)
    missing = [j for j in jobs if j not in rows]
    L = [f"route check {out.name}: wire new={meta['wire_new']} foreign={meta.get('wire_foreign')}",
         f"NN (split, explicit opponent_bin = the same binary) vs the tier's in-process games: "
         f"{len(res['nn_same'])} identical, {len(res['nn_diff'])} differ, {len(res['nn_missing'])} not in the tier",
         f"FX (side B in the foreign build's server): {len(res['fx_ok'])} completed with no gap, {len(res['fx_gap'])} gaps",
         f"no [duel] line: {len(missing)} {missing[:6]}"]
    L += [f"  REFUSED: {r}" for r in refused[:3]]
    for name, gap, diff in res["nn_diff"]:
        L.append(f"  DIFF {name} gaps={gap} " + " ".join(f"{k}:{o}->{n}" for k, (o, n) in diff.items()))
    (out / "route_report.txt").write_text("\n".join(L) + "\n")
    print("\n".join(L))
    return 0 if not res["nn_diff"] and not res["nn_missing"] and not missing else 1


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    k = sub.add_parser("packets")
    k.add_argument("--out")
    k.add_argument("--steps", type=int, default=40)
    k.add_argument("--batch", type=int, default=8, help="packets per inference agent")
    k.add_argument("--old-trace")
    k.add_argument("--new-trace")
    j = sub.add_parser("judge-manifest")
    j.add_argument("--out")
    j.add_argument("--second-set", type=int, default=4)
    j.add_argument("--lever", help='lever mode: JSON flags of the change, e.g. {"MTG_X": true}')
    c = sub.add_parser("classify")
    c.add_argument("--out", required=True)
    rc = sub.add_parser("route-check", help="the split route's identity check against the last tier run")
    rc.add_argument("--out")
    rc.add_argument("--deals", default="0", help="comma-separated tier deals to replay over the split (default 0)")
    rc.add_argument("--threads", type=int, default=0, help="0 = $(nproc); a lane run passes its slot count")
    rc.add_argument("--foreign-bin", help="another build's mtg: arm FX puts side B in its opponent server")
    rc.add_argument("--foreign-cards", help="that build's cards.json")
    rc.add_argument("--foreign-root", help="where that build's deck/profile paths resolve")
    rc.add_argument("--foreign-n", type=int, default=4, help="how many route games also get the FX arm")
    rr = sub.add_parser("route-report")
    rr.add_argument("--out", required=True)
    args = p.parse_args(argv)
    return {"packets": cmd_packets, "judge-manifest": cmd_judge_manifest, "classify": cmd_classify,
            "route-check": cmd_route_check, "route-report": cmd_route_report}[args.cmd](args)


if __name__ == "__main__":
    raise SystemExit(main())
