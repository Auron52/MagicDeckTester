#!/usr/bin/env python3
"""Deterministic claude-play INVARIANT sweep (workstream 4a, the mechanical half).

Drives the `--claude-play` stateless-replay protocol auto-following the engine's own
exposed default at every decision (a develop-greedy policy at `main_phase`, where the
protocol deliberately exposes no engine plan-pick), and asserts protocol/engine
invariants the autonomous smoke can't -- WITHOUT needing Claude to play well:

  HARD (blocking):
    - determinism   : same (deck, seed, gi, CSV) -> byte-identical decision block
                      (the property analyze-deck Stage 5d and the Workflow sweep rely on)
    - integrity     : every emitted block is valid JSON with a KNOWN `type`; main_phase
                      plan indices are contiguous 0..n-1 (strictly increasing when the menu is
                      truncated -- plans_total > emitted, a diversity-sampled subset); exit 70 (a
                      decision) until a single exit-0 `<<<CLAUDE_RESULT>>>`; no crash; per-type frame
                      checks (FRAME_CHECKS: gy_order offers every remaining card, rummage's AI subset
                      is a legal discard set matching its `def` flags)
    - progress      : decision_index strictly increases, turn is non-decreasing, and the
                      game reaches a RESULT within a decision cap (no infinite exit-70 loop)

  ADVISORY (reported, never blocks -- mana math / hidden state can't be verified from the
  protocol, and the skill warns false positives are the main failure mode):
    - a main_phase plan whose `casts` name a card not visible in hand / retrace_gy (could
      be a legitimate cascade / Aether-Vial deploy / staged-from-exile line) -> uncertain

This is NOT a play-quality judge -- that is the Claude judgment sweep (workstream 4b).
It is a regression guard for the oracle machinery + the engine's decision emission.

Usage:
    python scripts/play_invariants.py <deck.txt> --profile <deck.profile.json> \
        --seeds 8001 --games 4 [--max-turns 8] [--reveal 6] [--json]
Exit 1 on any HARD invariant violation (or harness/binary error).
"""
import argparse
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BIN = ROOT / "build/Release/mtg"
if not BIN.exists():
    BIN = ROOT / "build/Release/mtg.exe"

DECISION_CAP = 400            # a >8-turn game never needs this many decisions; a runaway does
KNOWN_TYPES = {
    "main_phase", "mulligan", "bottom", "vial_charge",
    "scry", "surveil", "reorder", "bottom_order", "divide", "target", "bounce",
    # The legend rule's keep-one board pick (CR 704.5j; LegendKeepPick). Emitted by the same writer as
    # `bounce` (WriteBounceDecisionJson) with `heuristic_default` indexing `legal`, so the generic
    # single-int reply follows the engine's autonomous keep. First hit by Walls (4 Arcades, 2 Boseiju).
    "legend_keep",
    # Global Ruin's keep-one-land-per-basic-type board click (each_player_keeps_one_land_per_basic_type; Last Stand,
    # 2026-12-24). Same writer as `bounce` / `legend_keep` (WriteBounceDecisionJson) with heuristic_default, so the
    # generic single-int reply follows the engine's autonomous keep.
    "keep_land",
    "dig", "discard", "expressive_iteration", "retrace_discard", "replicate", "land_entry",
    # Echo and cumulative upkeep use the same pay (1) / sacrifice (0) reply.
    # WriteEchoDecisionJson exposes heuristic_default, so reply_for's generic
    # single-int path follows the engine's choice.
    "echo",
    # Utopia Sprawl's as-enters colour selection is a single option index with
    # the engine's default exposed by the viewer, so reply_for's generic path applies.
    "choose_color",
    # Metallic Mimic's as-enters creature-type choice is an option index with
    # heuristic_default (Elemental for this deck); the generic reply follows it.
    # The newer creature_type prompt uses the same single-index reply contract.
    "choose_creature_type", "creature_type",
    # Serra's Emissary's as-enters card-type choice (Wild Pair deck): same single-index
    # reply contract with heuristic_default.
    "choose_card_type",
    # Finale's optional library search after an empty graveyard choice; one
    # option index, with heuristic_default emitted by the spell decision.
    "attack_mode",
    # "target player draws X" (Stroke of Genius): X picked at the cast, reply = X itself.
    "x_value",
    # sac-land additional cost (Shard Volley / Crop Rotation): single-int, engine default exposed.
    "sacrifice",
    # multi-consume put overrides (one 0/1 int per candidate): Dragonstorm put + Defense of the
    # Heart upkeep sac-tutor. Replied via the candidates' `def` flags (the AI's subset).
    "dragon", "sac_tutor",
    # cascade / Breaching Dragonstorm / Creative Technique free-cast offer (reply ai_pick, the
    # engine's autonomous take -- heuristic_default is -1 by the reference-protection convention,
    # so the generic fallback would decline every cast and diverge from autonomous play) and
    # Creative Technique's demonstrate yes/no (generic heuristic_default path).
    "free_cast", "demonstrate",
    # tutor pick at RESOLUTION (main.cpp WriteTutorDecisionJson): every tutor CAST since 543f540d
    # (2026-09-10) and a tutor ETB off a put. Single int, engine pick exposed as heuristic_default.
    "tutor_etb",
    # Extraplanar Lens's optional imprint uses the existing flicker-style
    # board choice. The emitted heuristic_default is a single option index.
    "flicker",
    # attach host / soulbond pairing (main.cpp WriteAttachHostDecisionJson: Armored Skyhunter's
    # attach, Raubahn's two stages, Silverblade Paladin's and Tandem Lookout's soulbond). One int,
    # the engine pick exposed as heuristic_default -- the generic fallback below follows it.
    # (Other emitted types still absent here -- jitte, revive, ... -- have not
    # been checked for single-int shape; add each with its reply rule when a deck reaches it.)
    "attach_host",
    # Nykthos Paragon's "you may put that many +1/+1 counters" (main.cpp
    # WriteLifegainCountersDecisionJson): reply = how many unused copies to spend (0..copies_unused),
    # the engine's count exposed as heuristic_default -- the generic fallback follows it. Missing here,
    # every SelesnyaLifegain game that cast a Paragon and gained life FAILED the gate as "unknown
    # decision type" (found on the v2 list's verify_deck run, 2026-10-22).
    "lifegain_counters",
    # Single-int picks with the engine default exposed as heuristic_default (the generic fallback follows it),
    # first reached by Red Elementals' verify_deck run (2026-11-15):
    #   gy_return_one -- main.cpp WriteGyReturnOneDecisionJson (Thunderkin Awakener's attack trigger, Abiding
    #                    Grace, Emeria): 0 = the alternative, i >= 1 = return candidates[i-1];
    #   face_up       -- WriteFaceUpDecisionJson (a face-down Firecat at the opponent's end step): option index or
    #                    -1 = done, re-asked after each flip;
    #   eot_put       -- WriteEotPutDecisionJson (Incandescent Soulstoke at the opponent's end step): option index
    #                    or -1 = put nothing, re-asked while another untapped source remains.
    "gy_return_one", "face_up", "eot_put",
    # The arrangement of a simultaneous graveyard event (Krovikan Horror; SpellEffects.h ArrangeGraveyardEvent ->
    # WriteTopDecisionJson, LookKind::GraveyardOrder): cards put into a graveyard at the same time are arranged by their
    # OWNER in any order. Asked once per card while two or more remain, bottom first; one option per remaining card.
    # Single int, heuristic_default = the provider's arrangement. Checked by check_gy_order. First reached by
    # Recursion's verify_deck run (2026-12-28).
    "gy_order",
    # "Discard any number of cards, then draw that many" (Celes, Cavalier of Flame; main.cpp WriteRummageDecisionJson):
    # ONE 0/1 int per candidate (the whole hand), like sac_tutor; the engine takes at most max_puts flagged cards.
    # Replied with the AI's subset (each candidate's `def`). Checked by check_rummage. First reached by Recursion's
    # verify_deck run (2026-12-28).
    "rummage",
    # Upkeep, combat, and cleanup response windows expose one indexed option per
    # legal response. Passing advances or resolves the stack; forced windows
    # (such as trigger ordering) have no pass and use their first option.
    "upkeep_priority",
}
D_START, D_END = "<<<CLAUDE_DECISION>>>", "<<<END_DECISION>>>"
R_START, R_END = "<<<CLAUDE_RESULT>>>", "<<<END_RESULT>>>"


def invoke(deck, profile, seed, gi, max_turns, reveal, choices):
    """One protocol step. Returns (rc, stdout). choices is a list[int]."""
    cmd = [str(BIN), str(deck), "--claude-play", "--seed", str(seed),
           "--game-index", str(gi), "--max-turns", str(max_turns), "--reveal", str(reveal)]
    if profile:
        cmd += ["--profile", str(profile)]
    cmd += ["--choices", ",".join(str(c) for c in choices)]
    # No timeout (CLAUDE.md): a single claude-play step on a hard board can legitimately
    # run for minutes, and killing it surfaces as an ERROR that reads like an engine defect.
    p = subprocess.run(cmd, capture_output=True, text=True)
    return p.returncode, p.stdout


def extract(out):
    """Return ('decision', obj, raw) | ('result', obj, raw) | ('none', None, '')."""
    if D_START in out and D_END in out:
        raw = out[out.index(D_START) + len(D_START):out.index(D_END)].strip()
        return "decision", json.loads(raw), raw
    if R_START in out and R_END in out:
        raw = out[out.index(R_START) + len(R_START):out.index(R_END)].strip()
        try:
            obj = json.loads(raw)
        except json.JSONDecodeError:
            obj = {"raw": raw}
        return "result", obj, raw
    return "none", None, ""


def develop_index(dec):
    """main_phase policy: play a land and cast as much as possible (deterministic).
    Prefer a plan that plays a land, then the most casts, tie-break lowest index. -1 = pass."""
    plans = dec.get("plans", [])
    if not plans:
        return -1
    def key(p):
        return (1 if p.get("land") else 0, len(p.get("casts", [])), -p.get("index", 0))
    return max(plans, key=key).get("index", 0)


def reply_for(dec):
    """Ints to append to the choice stream for this decision (1 for most; `need` for divide)."""
    t = dec.get("type")
    if t == "main_phase":
        return [develop_index(dec)]
    if t == "mulligan":
        return [int(dec.get("ai_choice", 1))]
    if t == "bottom":
        ai = dec.get("ai_choice", {})
        return [int(ai.get("index", 0) if isinstance(ai, dict) else ai)]
    if t == "vial_charge":
        return [int(dec.get("heuristic_default", 0))]
    if t == "upkeep_priority":
        options = dec.get("options", [])
        for option in options:
            if option.get("kind") == "pass":
                return [int(option["index"])]
        return [int(options[0]["index"])] if options else [0]
    if t == "free_cast":
        # Follow the ENGINE's autonomous line (ai_pick = take the cast), not heuristic_default:
        # that field is deliberately -1/decline (reference protection, see WriteFreeCastDecisionJson)
        # and declining every cascade/Dragonstorm/Technique free cast would diverge from play.
        ai = dec.get("ai_pick")
        return [int(ai)] if isinstance(ai, int) else [int(dec.get("heuristic_default", -1))]
    if t in ("dragon", "sac_tutor", "rummage"):
        # Multi-consume put override: ONE 0/1 int per candidate (in candidate order), following
        # the AI's default subset (each candidate's `def` flag). Like `divide`, the engine reads
        # len(candidates) ints from the stream, so supplying them all at once is required.
        cands = dec.get("candidates", [])
        return [1 if c.get("def") else 0 for c in cands] if cands else [0]
    if t == "divide":
        # One int per legal target (in order), each = its engine default (all-to-face).
        # This is the ONLY multi-consume decision: it reads `need` ints from the stream,
        # so supplying fewer makes the engine correctly re-emit the same decision.
        legal = dec.get("legal_targets", [])
        return [int(x.get("default", 0)) for x in legal] if legal else [0]
    # generic single-int sub-decisions: follow the engine's exposed default.
    for k in ("heuristic_default", "heur_option", "default", "def_index"):
        if isinstance(dec.get(k), int):
            return [dec[k]]
    ai = dec.get("ai_choice")
    if isinstance(ai, int):
        return [ai]
    if isinstance(ai, dict) and isinstance(ai.get("index"), int):
        return [ai["index"]]
    return [0]  # safe fallback: first option


def check_gy_order(dec):
    """HARD integrity of a `gy_order` frame. The owner may arrange a simultaneous graveyard event in ANY order, so the
    frame must offer every remaining card as the next one in (one option each, in `looked` order: `top` = that card,
    `away` = the rest), only while two or more remain (one card has nothing to order), and its default must be one of
    those options. Returns a list of violation strings."""
    out = []
    looked = [c.get("name") for c in dec.get("looked", [])]
    opts = dec.get("options", [])
    if dec.get("away_zone") != "graveyard":
        out.append(f"gy_order away_zone {dec.get('away_zone')!r} (expected 'graveyard')")
    if len(looked) < 2:
        out.append(f"gy_order asked with {len(looked)} card(s) (needs >= 2 to order)")
    if len(opts) != len(looked):
        out.append(f"gy_order offers {len(opts)} option(s) for {len(looked)} card(s): every card may go in next")
    for i, o in enumerate(opts):
        want_away = looked[:i] + looked[i + 1:]
        if (o.get("index") != i or o.get("shuffle") or o.get("top") != looked[i:i + 1]
                or o.get("away") != want_away):
            out.append(f"gy_order option {i} is not 'put {looked[i] if i < len(looked) else '?'} next' "
                       f"(index {o.get('index')}, top {o.get('top')}, away {o.get('away')})")
            break
    hd = dec.get("heuristic_default")
    if not (isinstance(hd, int) and 0 <= hd < len(opts)):
        out.append(f"gy_order heuristic_default {hd!r} outside 0..{len(opts) - 1}")
    return out


def check_rummage(dec):
    """HARD integrity of a `rummage` frame ("discard any number of cards, then draw that many [+ bonus]"). Any number is
    legal, including none, so every hand card is a candidate (indices 0..n-1, n >= 1: an empty hand asks nothing), the
    AI's subset `ai_set` is a set of distinct candidate indices no larger than `max_puts`, and each candidate's `def`
    flag is exactly its membership in `ai_set` (the reply the driver sends). Returns a list of violation strings."""
    out = []
    cands = dec.get("candidates", [])
    n = len(cands)
    if n == 0:
        out.append("rummage asked with no candidates (an empty hand asks nothing)")
    if [c.get("index") for c in cands] != list(range(n)):
        out.append(f"rummage candidate indices not contiguous 0..{n - 1}")
    mp = dec.get("max_puts")
    if not (isinstance(mp, int) and mp >= 0):
        out.append(f"rummage max_puts {mp!r} not a non-negative int")
        mp = n
    ai = dec.get("ai_set", [])
    if not all(isinstance(i, int) and 0 <= i < n for i in ai) or len(set(ai)) != len(ai):
        out.append(f"rummage ai_set {ai} is not a set of candidate indices")
    elif len(ai) > mp:
        out.append(f"rummage ai_set takes {len(ai)} card(s) > max_puts {mp}")
    elif any(bool(c.get("def")) != (c.get("index") in ai) for c in cands):
        out.append(f"rummage candidate def flags disagree with ai_set {ai}")
    return out


FRAME_CHECKS = {"gy_order": check_gy_order, "rummage": check_rummage}


# Suffixes of the DB-synthesized cast faces (src/cards/CardDatabase.cpp): each names a cast variant of
# the hand card before the suffix.
SYNTH_FACE_SUFFIXES = (" (Face-down)", " (Kicked)", " (Bestowed)")


def cast_availability_advisory(dec):
    """ADVISORY only: a main_phase plan casting a card not visible in hand/retrace_gy.
    Not a hard flag -- cascade / Vial deploy / staged-from-exile legitimately do this."""
    me = dec.get("me", {})
    hand = {c.get("name") for c in me.get("hand", [])}
    yard = set(me.get("retrace_gy", []))
    # Battlefield-permanent ABILITY activations (sac outlets, Call of the Wild's reveal-top,
    # Wirewood Lodge's untap) ride the casts list under the SOURCE permanent's name -- visible on
    # the battlefield, never in hand. Same rationale as the Token skip below: activation noise,
    # not a hand-desync signal.
    bf = {c.get("name") for c in dec.get("battlefield", me.get("battlefield", []))
          if isinstance(c, dict)}
    notes = []
    for p in dec.get("plans", []):
        for c in p.get("casts", []):
            # Sac-outlet activations ride the casts list (references match on that multiset) and
            # name a battlefield PERMANENT; a token source ("Treasure Token") is never hand-castable
            # by definition, so it is noise for this advisory, not a hand-desync signal.
            if c.endswith(" Token"):
                continue
            if c in bf:
                continue
            # A DB-synthesized face ("<X> (Face-down)" morph, "<X> (Kicked)", "<X> (Bestowed)",
            # CardDatabase.cpp) is a variant of card <X>: a cast of it consumes hand card <X>, and a
            # turn-face-up rides the casts list under the FACE's name while the owner's battlefield row
            # names the real card <X>.
            base = c
            for suffix in SYNTH_FACE_SUFFIXES:
                if c.endswith(suffix):
                    base = c[: -len(suffix)]
                    break
            if base in bf:
                continue
            if base not in hand and base not in yard:
                notes.append(f"turn {dec.get('turn')} plan {p.get('index')}: casts '{c}' "
                             f"not in hand/retrace_gy (cascade/vial/staged? -> verify)")
    return notes


def drive_game(deck, profile, seed, gi, max_turns, reveal, determinism_samples=3):
    """Drive one game to completion. Returns {seed, gi, decisions, result, flags, advisories}."""
    flags, advisories = [], []
    choices = []
    transcript = []          # (prefix_choices_tuple, raw_block) for determinism re-checks
    last_di, last_turn = -1, -1
    result = None
    seen_menus = set()       # (turn, phase, plan summaries) of main_phase menus already answered

    for step in range(DECISION_CAP + 1):
        rc, out = invoke(deck, profile, seed, gi, max_turns, reveal, choices)
        kind, obj, raw = extract(out)

        if kind == "result":
            if rc != 0:
                flags.append(f"result block but exit={rc} (expected 0)")
            result = obj
            break
        if kind == "none":
            flags.append(f"no decision/result block at step {step} (exit={rc}); stdout head={out[:200]!r}")
            break
        # a decision:
        if rc != 70:
            flags.append(f"decision block but exit={rc} (expected 70) at step {step}")
        t = obj.get("type")
        if t not in KNOWN_TYPES:
            flags.append(f"unknown decision type {t!r} at step {step} (unwired in play_invariants?)")
            break
        di = obj.get("decision_index", last_di)
        if isinstance(di, int):
            if di < last_di:
                flags.append(f"decision_index went BACKWARDS: {di} after {last_di}")
            elif di == last_di and step > 0:
                # Same decision re-emitted: the engine is correctly asking for more input
                # for a multi-consume decision the driver under-supplied (coverage gap),
                # NOT an engine bug -> advisory, and the loop will supply the rest.
                advisories.append(f"driver under-supplied a {t} decision at di {di} "
                                  f"(multi-consume coverage gap; re-emitted)")
            last_di = di
        turn = obj.get("turn", last_turn)
        if isinstance(turn, int) and turn < last_turn:
            flags.append(f"turn went backwards: {turn} after {last_turn}")
        last_turn = turn if isinstance(turn, int) else last_turn
        if t == "main_phase":
            plans = obj.get("plans", [])
            # A TRUNCATED menu (plans_total > emitted) is a diversity-sampled SUBSET of the full
            # plan list -- one representative per distinct cast set first -- so its indices are
            # strictly increasing but legitimately non-contiguous. An untruncated menu must still
            # be exactly 0..n-1.
            truncated = isinstance(obj.get("plans_total"), int) and obj["plans_total"] > len(plans)
            # A COLLAPSED menu (`plans_hidden` > 0: sac-loop bundles, the pod fan, the tutor/wish
            # cast fan folded to one entry -- main.cpp hide_bundle) keeps REAL engine indices too,
            # so it is strictly increasing with gaps; its indices must still fit inside
            # emitted + hidden (the engine's own plan count).
            hidden = obj.get("plans_hidden") if isinstance(obj.get("plans_hidden"), int) else 0
            if hidden > 0 and not truncated:
                top = max((p.get("index", -1) for p in plans if isinstance(p.get("index"), int)),
                          default=-1)
                if top >= len(plans) + hidden:
                    flags.append(f"collapsed menu index {top} beyond emitted+hidden "
                                 f"{len(plans) + hidden} at turn {obj.get('turn')}")
                truncated = True   # strictly-increasing check below
            prev_idx = -1
            for i, p in enumerate(plans):
                idx = p.get("index")
                bad = (not isinstance(idx, int)) or (truncated and idx <= prev_idx)                       or (not truncated and idx != i)
                if bad:
                    flags.append(f"plan indices not {'increasing' if truncated else 'contiguous'} "
                                 f"at turn {obj.get('turn')}: index {idx} at position {i}")
                    break
                prev_idx = idx if isinstance(idx, int) else prev_idx
            advisories += cast_availability_advisory(obj)

        if t in FRAME_CHECKS:
            flags += [f"{f} at step {step} (turn {obj.get('turn')})" for f in FRAME_CHECKS[t](obj)]

        transcript.append((tuple(choices), raw))
        reply = reply_for(obj)
        # A repeated menu can be a dropped phantom cast or a legal zero-cost action cycle
        # (Lightning Greaves moving between creatures in Boars). A real player passes after
        # revisiting the same menu. The viewer auditor uses this same progress rule. If passing
        # still cannot advance, the decision cap continues to flag the genuine runaway.
        if t == "main_phase":
            key = (obj.get("turn"), obj.get("phase"),
                   tuple(p.get("summary", "") for p in obj.get("plans", [])))
            if key in seen_menus and reply != [-1]:
                if obj.get("dropped_casts"):
                    # dropped_reasons (the engine's per-drop reason, Q37): what the cast was short of.
                    why = "; ".join(r for r in (obj.get("dropped_reasons") or []) if r)
                    advisories.append(f"phantom plan re-offered at turn {obj.get('turn')}: dropped "
                                      f"{obj.get('dropped_casts')}" + (f" ({why})" if why else "")
                                      + " -- driver passed")
                else:
                    advisories.append(f"repeated main-phase menu at turn {obj.get('turn')}: "
                                      "driver passed a repeatable action cycle")
                reply = [-1]
            seen_menus.add(key)
        choices += reply
    else:
        flags.append(f"did not reach a result within {DECISION_CAP} decisions (runaway?)")

    # Determinism: re-invoke a sample of prefixes and assert byte-identical decision blocks.
    if transcript:
        n = len(transcript)
        idxs = sorted(set([0, n // 2, n - 1]))
        for i in idxs:
            pref, raw = transcript[i]
            _, out2 = invoke(deck, profile, seed, gi, max_turns, reveal, list(pref))
            k2, _, raw2 = extract(out2)
            if k2 != "decision" or raw2 != raw:
                flags.append(f"NON-DETERMINISTIC replay at prefix#{i} (len {len(pref)}): "
                             f"block differs on re-invocation")

    return {"seed": seed, "gi": gi, "decisions": len(transcript),
            "result": result, "flags": flags, "advisories": advisories}


def run_sweep(deck, profile, seeds, games, max_turns, reveal):
    games_out = []
    for seed in seeds:
        for gi in range(games):
            # The shuffle reads the SEED alone, so each index needs its own seed (the batch runner's S+gi convention).
            # Passing the base seed for every index replayed ONE game per seed (every sweep before 2026-12-31).
            games_out.append(drive_game(deck, profile, seed + gi, gi, max_turns, reveal))
    hard = [(g["seed"], g["gi"], f) for g in games_out for f in g["flags"]]
    adv = [(g["seed"], g["gi"], a) for g in games_out for a in g["advisories"]]
    total_dec = sum(g["decisions"] for g in games_out)
    return {"ok": not hard, "games": len(games_out), "decisions": total_dec,
            "hard": hard, "advisories": adv, "per_game": games_out}


def main():
    ap = argparse.ArgumentParser(description="Deterministic claude-play invariant sweep.")
    ap.add_argument("deck")
    ap.add_argument("--profile", default=None)
    ap.add_argument("--seeds", default="8001", help="comma-separated base seeds")
    ap.add_argument("--games", type=int, default=4, help="game-indices 0..games-1 per seed")
    ap.add_argument("--max-turns", type=int, default=8)
    ap.add_argument("--reveal", type=int, default=6)
    ap.add_argument("--json", action="store_true")
    args = ap.parse_args()

    if not BIN.exists():
        print(f"FAIL: claude-play binary not built at {BIN}", file=sys.stderr)
        return 1
    seeds = [int(s) for s in args.seeds.split(",") if s.strip()]
    res = run_sweep(args.deck, args.profile, seeds, args.games, args.max_turns, args.reveal)

    if args.json:
        print(json.dumps({k: res[k] for k in ("ok", "games", "decisions", "hard", "advisories")}, indent=2))
        return 0 if res["ok"] else 1

    print(f"Drove {res['games']} game(s), {res['decisions']} decisions "
          f"({len(seeds)} seed(s) x {args.games} gi).")
    if res["hard"]:
        print(f"\nHARD INVARIANT VIOLATIONS ({len(res['hard'])}):")
        for s, gi, f in res["hard"]:
            print(f"  seed {s} gi {gi}: {f}")
    else:
        print("All hard invariants hold (determinism, integrity, progress).")
    if res["advisories"]:
        print(f"\nADVISORIES ({len(res['advisories'])}) -- verify (cascade/vial/staged are legitimate):")
        for s, gi, a in res["advisories"][:20]:
            print(f"  seed {s} gi {gi}: {a}")
        if len(res["advisories"]) > 20:
            print(f"  ... and {len(res['advisories']) - 20} more")
    return 0 if res["ok"] else 1


if __name__ == "__main__":
    sys.exit(main())
