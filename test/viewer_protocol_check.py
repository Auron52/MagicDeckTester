#!/usr/bin/env python3
"""Viewer-protocol regression check (backend/contract layer).

The tools/play GUI is a thin subprocess bridge over the engine's stateless
`--claude-play` protocol (see tools/play/README.md), so guarding that protocol
guards the viewer. This check replays each saved
`references/<deck>/claude_s<seed>_gi<gi>.json` game (real played lines = good
exercise cases) step by step, asserting the CONTRACT holds at every step:

  * every emitted decision is well-formed JSON with the required keys/types,
  * the replay runs to a clean terminal (CLAUDE_RESULT) or a valid decision,
    never an engine error / crash / malformed frame.

These are the interface guarantees the GUI is built against; they should stay
green across engine changes. A CONTRACT failure exits non-zero (a real break).

Replay is by INTENT, not by raw index (see check_reference): recorded picks are
re-anchored by plan CONTENT, decision points a reference predates are answered
from the engine's own heuristic_default, and recorded points the engine no
longer reaches are skipped when the human declined them. This is what keeps the
user-owned references stable across engine evolution (per
docs/design/decision-indexed-choice-protocol.md: absent answer -> engine
default). What the walk can then still surface, as information:

  repaired      the line reproduces after index repair / default answers
                (no action: the checker reproduces it -- the user is NEVER asked to re-save),
  play-drift    the line replays mechanically but ends in a DIFFERENT
                outcome -- a real behaviour change to review,
  shuffle-dead  a recorded plan is gone AND the hand differs: a mid-game
                reshuffle moved the draws -- an AGENT's job to root-cause and restore (USER
                2026-10-06: "I shouldn't need to re-save a reference. It is up to you to fix it"),
  ENUM-GAP      a recorded plan is gone with an IDENTICAL hand: the engine
                stopped offering a plan for the same state -- investigate,
  mull-drift    the engine opens a different hand; the recorded game no longer
                occurs (references without a recorded mulligan only).

Usage:  python3 test/viewer_protocol_check.py                 # all references, serial
        python3 test/viewer_protocol_check.py --threads 12    # full sweep in seconds
        python3 test/viewer_protocol_check.py --strict        # FAIL on play-drift / enum-gap / board-diverged
        python3 test/viewer_protocol_check.py --sample        # one ref per deck (quick sanity)
        MTG_BIN=path python3 test/viewer_protocol_check.py    # against a specific binary

test/regression.sh runs the full sweep --strict (threaded) in REGRESSION mode -- one mode, not all
three: this is a whole-corpus replay, so re-running it in smoke and overnight re-measured the same
thing (VPC_ALWAYS=1 forces it in any mode, VPC_SKIP=1 skips it).
"""
import collections, json, os, re, subprocess, sys, glob, tempfile, time, threading

MTG = os.environ.get("MTG_BIN", "./build/Release/mtg")
# The passive opponent's scheduled creatures ("1/1 Creature" spawns) carry card numbers from this
# base up (GameState.h next_opp_spawn_number). Before 2026-09-16 they all carried 0, which is how a
# recorded blink of one reads (blink_target 0, summary "blink #0"); find_plan maps that legacy
# target onto today's ids.
OPP_SPAWN_BASE = 500000
STRICT = "--strict" in sys.argv[1:]

# §2a REPLAY COMPAT (MTG_TREASURE_PAY_SOURCE -- lump-mana-sources-as-payment-sources.md §2a, and
# mana-order-and-reserve-overhaul.md). With the flag on, an amount-1 pay-sac source (Treasure
# Token) is a PAYMENT source, not a per-colour SacForMana plan action -- so references recorded
# under the action fan encode plans ("cast: Zada, Treasure Token: sacrifice for {R}x1") and
# re-prompt frames (offered again because crackable Treasures were still actions) that can no
# longer occur verbatim. Two env-gated repairs keep those recordings replayable WITHOUT weakening
# the gate -- the drift test (same won + win_turn as recorded) still decides pass/fail
# (USER 2026-08-25: permission conditional on reproducing the same win turn):
#   1. find_plan tier 3: match a recorded plan MODULO its Treasure-sac actions (the sac is now
#      implicit in payment; the colour choice moves to the payment solver, the same class of
#      information the stale-index repair already re-derives).
#   2. Frame alignment: skip a recorded main-phase frame that (a) answered PASS and (b) sits
#      strictly BEFORE the engine's current frame -- the fan-era re-prompt that no longer fires
#      because there is no crack action left to offer. A stale frame that recorded a REAL cast is
#      never skipped: losing it is genuine content loss and must surface as drift.
# Scope: card name "Treasure Token" -- the only amount-1 pay-sac source (`sac_count` cannot
# distinguish it: Lotus Bloom also records sac_count 1 but is amount 3 and KEEPS its action fold).
# MTG_TREASURE_PAY_SOURCE is default-ON in the engine since the 89076b85 flip (EnvOn(..., true):
# unset means ON, =0 means off). The checker's mirror must use the same default -- the original
# presence-only read (`bool(_tps)`) left the compat DORMANT exactly when the engine behaviour was
# on by default, so every treasure-naming reference gapped (Mirrorwing s9_gi8, 2026-08-26).
_tps = os.environ.get("MTG_TREASURE_PAY_SOURCE")
TREASURE_PAY_COMPAT = _tps != "0"
# Optional free_cast prompts the engine no longer offers a human because it always takes them
# (USER 2026-12-13). A recorded TAKE of one replays losslessly by skipping the dead frame.
ALWAYS_TAKEN_FREE_CAST = {"Isochron Scepter (cast copy)", "Pyromancer Ascension (add quest counter)"}


def always_taken_free_cast(source):
    """A free_cast prompt the engine no longer shows a human (USER 2026-12-13): the Scepter copy, the Ascension
    counter, and any "<card> (suspend)" cast off the last time counter (provider default, Rift Bolt et al.)."""
    return source in ALWAYS_TAKEN_FREE_CAST or str(source or "").endswith(" (suspend)")
PAY_SAC_NAMES = {"Treasure Token"}
# ON-DEMAND sac-for-mana sources (engine IsOnDemandSacDef; docs/design/sac-for-mana-on-demand.md, USER 2026-11-04:
# "it should be on-demand and only done that way"). Lotus Bloom and Lake of the Dead are cracked by the PAYER when a
# cost needs them and are never a plan action, unconditionally (no engine flag). A recorded crack is the same
# implicit-payment case as a Treasure's: the plan is matched MINUS it (tier 3 below), and the drift test still
# decides. A recorded crack is an action naming one of these with `sacout` or a `float_color` (Lotus Bloom's other
# recorded actions -- the suspend, the cast off suspend -- carry neither).
ON_DEMAND_SAC_NAMES = {"Lotus Bloom", "Lake of the Dead"}


def is_implicit_pay_sac(a):
    """A recorded plan action the engine now makes inside payment (see PAY_SAC_NAMES / ON_DEMAND_SAC_NAMES)."""
    name = a.get("card")
    if name in ON_DEMAND_SAC_NAMES:
        return a.get("verb", "") != "suspend" and bool(a.get("sacout") or a.get("float_color"))
    return TREASURE_PAY_COMPAT and bool(a.get("sacout")) and name in PAY_SAC_NAMES

# Per-replay ADDRESS-SPACE cap, in MB (MTG_REPLAY_AS_CAP_MB; 0 disables). A replay is an ordinary
# few-MB run -- the whole 208-reference sweep peaks around 90 MB per process -- but the plan
# enumerator's fan-out is combinatorial in the number of untapped fungible sac sources, and this
# sweep runs `--threads` of them AT ONCE. When one went unbounded (a Mirrorwing board with 9
# Treasures: 10,077,696 materialised plans, see docs/design/claude-play-unprune-blowup.md) at
# --threads $(nproc) it did not fail a reference, it OOM'd the machine and killed the user's
# session. The cap turns that back into one reference reporting a bad_alloc. Applied via `sh -c
# ulimit` rather than subprocess's preexec_fn, which is not safe under a ThreadPoolExecutor.
AS_CAP_MB = int(os.environ.get("MTG_REPLAY_AS_CAP_MB", "4096"))

# Plan-space bound for a REPLAY, in odometer POSITIONS (passed as MTG_VIEWER_PLAN_CAP_POSITIONS;
# see replay()). Deliberately well under the viewer's own 65,536, and the reason is that AT THE
# VIEWER'S BOUND THIS CHECKER CANNOT RUN SAFELY. Two measurements, 2026-10-03:
#
#   * the ENGINE side: one position yields several plans, so a KittyEquipment v2 T3 frame
#     materialises ~420k plans = 3.22 GB, over the 4 GB MTG_REPLAY_AS_CAP_MB ulimit. That is the
#     `std::bad_alloc` behind two permanently un-replayed references (claude_s2_gi1, claude_s8_gi7);
#   * the far bigger PYTHON side, which is the one that was never priced: this checker runs
#     emission UNCAPPED (MTG_PLAY_PLANS_CAP=0, below), so it holds that frame's ~300 MB of decision
#     JSON as a string and then as parsed objects, PER THREAD. At --threads 4 the checker process
#     itself reached 5.7 GB RSS and took a 23 GB box to 0 available, with a 32-thread generation
#     running on it. The ulimit bounds the children; nothing bounded the parent.
#
# WHY A SMALLER BOUND IS THE RIGHT ANSWER rather than a bigger cap. A replay is not browsing a
# menu: it reproduces ONE line that the reference already names, and the walk resolves it by
# CONTENT (find_plan). Everything the bound removes is menu the replay never reads. What it costs
# is that stored indices shift more often, so references report `repaired` instead of `ok` -- a
# cosmetic class under the user's own rule for references (the win turn and the intended line are
# what must hold, not the encoding), and 350 of 442 were already in that class.
#
# DO NOT instead RAISE THE ULIMIT. That cap exists because the unbounded version killed the user's
# session (docs/design/claude-play-unprune-blowup.md).
VALVE_POSITIONS = os.environ.get("MTG_REPLAY_VALVE_POSITIONS", "8192")


def capped(args):
    """`args`, wrapped so the child runs under the address-space cap (unwrapped when disabled)."""
    if AS_CAP_MB <= 0:
        return args
    return ["/bin/sh", "-c", f'ulimit -v {AS_CAP_MB * 1024}; exec "$@"', "sh"] + args

# references/<dir> -> (deckfile, profile), RESOLVED FROM THE FOLDER LAYOUT rather than
# hand-maintained. USER 2026-09-05: "Can we make that automatic? It's annoying to keep having it be
# a manual step."
#
# The manual map was the same one-line fix five times running -- StompySurprise (2026-08-23),
# Minotaur (2026-08-28), Dragons (2026-08-29), BreachingDragonstorm (2026-09-03), Fluctuator
# (2026-09-05). Every one had the identical shape: a deck was onboarded, its cases were added to
# test/regression_cases.sh, and THIS list was forgotten -- so the first games anyone hand-played
# arrived as CONTRACT-FAIL, which means NOT REPLAYED. The gate going red was the design working;
# what was broken is that the fact lived in two places and only one of them got updated.
#
# So derive it. docs/design/per-deck-folder-layout.md already fixes the layout as
# decks/<name>/<name>.{cod,txt} + decks/<name>/<name>.profile.json, which is exactly the pair this
# map needs, and the reference dir is the deck name (with '_' standing in for a space, since a
# reference directory cannot easily carry one). Verified against the 18 hand-written rows this
# replaces: all 18 resolve to byte-identical paths, with ONE genuine exception below.
#
# A dir that still cannot be resolved is a LOUD contract-fail at the game (see below), not a silent
# skip -- the automation removes the chore, not the alarm.
# NO OVERRIDES, and the one that used to live here was WRONG -- it cost five references.
#
# It bound references/Mirrorwing_Dragon/ to decks/Mirrorwing Dragon/v1-twinflame-anger/, claiming
# "this deck's list lives in a per-VARIANT subfolder, so there is no decks/<name>/<name>.cod to
# find". That is simply false: decks/Mirrorwing Dragon/Mirrorwing Dragon.cod exists and is the
# SHIPPING list. The five games in the reference folder's root were played on the shipping list, so
# replaying them against the archived v1 list opened a different hand every time and all five
# reported as mull-drift ("the recorded game no longer occurs") -- five hand-played, user-owned
# games silently not being checked by anything.
#
# This is the SAME defect scripts/ref_bench.py documents and already fixed on its own side: "when a
# deck's shipping list is replaced, its folder keeps accumulating references for the NEW list beside
# the old ones, and no single folder->deck binding can describe a mixture." The remedy is that a
# promotion MOVES the old list's references down into references/<Deck>/v<N>-<slug>/ beside it, so
# each folder describes exactly one list again and the mixture never forms.
#
# THE GLOB IS RECURSIVE (references/**/claude_s*_gi*.json), so those versioned folders ARE in scope
# and resolve via _deck_for()'s <deck>/<version> shape -- see USER 2026-10-02 below. A comment here
# used to claim the glob was "deliberately ONE LEVEL, covering references/<deck>/claude_*.json
# only"; that was true before 2026-10-02 and outlived the change by twelve days, in the one file
# whose own lesson is that "a hand-written override outlived the fact it described". It mattered on
# 2026-10-14: the KittyEquipment v3 promotion turned on whether an ARCHIVED list keeps being
# replayed, and the stale comment said it would not.
#
# The lesson is not "check this row" but "a hand-written override outlived the fact it described".
# Derivation cannot go stale that way, so there is nothing here to maintain.
_DECK_OVERRIDES = {}

_REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def _resolve_deck_dir(ref_dir):
    """decks/... for a references/<dir>, or None. `<dir>` is `<deck>` OR `<deck>/<version>`.

    A VERSIONED list keeps its references one level deeper -- references/<Deck>/v<N>-<slug>/ --
    because a reference belongs to the list it was PLAYED on (CLAUDE.md's archive convention;
    server.js `refsOnArchivedList`). Its decklist lives at decks/<Deck>/v<N>-<slug>/<Deck>.cod,
    where the FILE is named for the deck and only the FOLDER carries the version.

    Both shapes resolve here (USER 2026-10-02: *"We should check all of the references for all
    versions automatically... we want to leverage everything the user has created to ensure the
    engine is solid."*). Before this, the versioned shape resolved to nothing and its references
    were gated by NOTHING -- the same blind spot this file already records for 30 Goblins + 10
    Creature Giving games, re-opened by a layout convention that arrived later.
    """
    parts = ref_dir.split("/")
    cands = [ref_dir]
    # The underscore->space fallback applies to the DECK segment only (references/Creature_Giving ->
    # "decks/Creature Giving"). Rewriting the whole path would mangle a version slug that contains
    # one; slugs use hyphens by convention, but guessing is what this is replacing.
    if "_" in parts[0]:
        cands.append("/".join([parts[0].replace("_", " ")] + parts[1:]))
    # ...and the viewer's OWN mapping, inverted. server.js names a reference folder safeStem(deck) --
    # every character outside [A-Za-z0-9_-] becomes "_" -- so "Maze's End" saves to references/
    # Maze_s_End, which the space-only fallback above cannot reach ("Maze s End"). Every Maze's End
    # reference the user recorded was therefore a CONTRACT-FAIL "unknown deck dir" and replayed by
    # nothing (found 2026-11-19 checking the USER's reference 4). Derived, like everything here: any
    # decks/ folder whose safeStem is this segment.
    try:
        for d in sorted(os.listdir(os.path.join(_REPO_ROOT, "decks"))):
            if d != parts[0] and re.sub(r"[^A-Za-z0-9_-]+", "_", d) == parts[0]:
                cands.append("/".join([d] + parts[1:]))
    except OSError:
        pass
    for cand in cands:
        cparts = cand.split("/")
        base = "/".join(["decks"] + cparts)
        if not os.path.isdir(os.path.join(_REPO_ROOT, base)):
            continue
        stem = cparts[0]          # the decklist is named for the DECK, never for the version folder
        # A list named after neither the folder (decks/Vampires/Vampire.cod): the deck folder's ONE
        # top-level decklist names the stem, as in server.js folderDecklist / deck_registry (2026-10-21).
        stems = [stem]
        only = _unique_decklist_stem(os.path.join(_REPO_ROOT, "decks", stem))
        if only and only.lower() != stem.lower():
            stems.append(only)
        # Matched CASE-INSENSITIVELY, as the user's (Windows) filesystem matches it: Soldiers ships as
        # decks/Soldiers/soldiers.cod, which the viewer finds and saves references for, while an
        # exact-name lookup here found nothing and its six references were never replayed.
        for s in stems:
            for ext in (".cod", ".txt"):
                hit = _ci_entry(os.path.join(_REPO_ROOT, base), s + ext)
                if not hit:
                    continue
                fstem = hit[:-len(ext)]
                deck = f"{base}/{hit}"
                prof = f"{base}/{fstem}.profile.json"
                if os.path.exists(os.path.join(_REPO_ROOT, prof)):
                    return (deck, prof)
    return None


def _is_suboptimal(path):
    return os.path.relpath(path, "references").startswith("suboptimal" + os.sep)


def _superseded_suboptimal(path):
    """A suboptimal game with a PROPER reference for the same deck and shuffle
    (references/<same dir>/<same claude_s<seed>_gi<gi>.json>) is superseded: the proper one already
    bounds the engine at least as tightly, so the suboptimal copy is not replayed (USER 2026-10-22:
    "it is arguable whether we need to do this for games that we have a proper reference for")."""
    rel = os.path.relpath(path, os.path.join("references", "suboptimal"))
    return _is_suboptimal(path) and os.path.exists(os.path.join("references", rel))


def _unique_decklist_stem(d):
    """-> the file stem of `d`'s ONE top-level decklist (.cod|.txt), else None (none, or several).
    Same contract as scripts/deck_registry._unique_decklist_stem."""
    try:
        lists = [e for e in os.listdir(d)
                 if e.lower().endswith((".cod", ".txt")) and os.path.isfile(os.path.join(d, e))]
    except OSError:
        return None
    return os.path.splitext(lists[0])[0] if len(lists) == 1 else None


def _ci_entry(d, name):
    """-> the entry of `d` named `name`, case-insensitively (exact match first), else None.
    Same contract as scripts/deck_registry.ci_entry -- INCLUDING its exact match from the LISTING, never
    os.path.exists: on a case-insensitive filesystem (Windows; this container's /workspaces mount)
    exists() is True for any spelling, so this returned the name it was ASKED for instead of the one on
    disk. deck_registry fixed that 2026-10-08; this copy kept the old line until 2026-10-23, which is why
    test/deck_case_resolution_check.py failed whenever its scratch tree sat on such a mount."""
    try:
        entries = os.listdir(d)
    except OSError:
        return None
    if name in entries:
        return name
    hits = [e for e in entries if e.lower() == name.lower()]
    return hits[0] if len(hits) == 1 else None


class _DeckMap(dict):
    """Lazy references/<dir> -> (deck, profile). Overrides win; everything else is derived once."""

    def __missing__(self, ref_dir):
        hit = _resolve_deck_dir(ref_dir)
        if hit is None:
            raise KeyError(ref_dir)
        self[ref_dir] = hit
        return hit

    def __contains__(self, ref_dir):
        try:
            self[ref_dir]
        except KeyError:
            return False
        return True


DECKS = _DeckMap(_DECK_OVERRIDES)

DEC_RE = re.compile(r"<<<CLAUDE_DECISION>>>\s*(\{.*?\})\s*<<<END_DECISION>>>", re.S)
RES_RE = re.compile(r"<<<CLAUDE_RESULT>>>\s*(\{.*?\})\s*<<<END_RESULT>>>", re.S)


# Decision types that ride a KEYED SIDE-CHANNEL, not the positional --choices stream: their recorded
# `chosen` must NOT be folded into --choices (that would desync the positional replay). They are
# reconstructed separately in side_channel_args() and passed as --firebreathe / --storage-hold.
SIDE_CHANNEL_TYPES = {"firebreathe", "storage_hold", "jitte"}


# Decision types that --force-mulligan resolves INTERNALLY (keep/mull answers and the bottoming
# picks both come from the forced spec), so the engine never calls the external chooser for them
# and they consume no --choices slot under force.
FORCED_MULLIGAN_TYPES = {"mulligan", "bottom"}


def flatten_choices(decisions, drop_mulligan=False):
    """The GUI encodes a multi-pick decision as a list `chosen`; the --choices
    CSV is a flat pick stream, so a list contributes its picks in order. Side-channel
    decisions (firebreathe / storage_hold) consume NO --choices slot and are skipped here.

    drop_mulligan: under --force-mulligan the engine resolves the mulligan AND the bottoming
    internally and NEVER calls the external chooser for them, so those recorded picks consume no
    --choices slot either. Folding them in shifts the whole positional stream (the turn-1 main
    phase then eats the keep/mull answer) and every downstream pick reads as "enumeration drift".
    Must mirror force_arg(): drop iff the reference is being forced."""
    out = []
    for d in decisions:
        t = d.get("decision", {}).get("type")
        if t in SIDE_CHANNEL_TYPES:
            continue
        if drop_mulligan and t in FORCED_MULLIGAN_TYPES:
            continue
        c = d["chosen"]
        out += [int(x) for x in c] if isinstance(c, list) else [int(c)]
    return out


def recorded_attackers(decisions):
    """turn -> the attacker names the RECORDING's combat declared that turn, parsed from the
    play-viewer combat events ("⚔ attacked: A (2), B (3) — 5 to opponent (20→15)"). The attack
    declaration is engine-automatic and its heuristic reads the spare-mana pools, so mana-model
    work legitimately re-decides WHO attacks -- which can tap a creature the recorded post-combat
    line needed as a mana source and kill the replay (FiveColour s9_gi8: the tap-order bundle sent
    Deathrite Shaman in on T4 and the recorded Cannons+Faeburrow+Oko line became unpayable). The
    events pin the recorded attack, so the replay passes it back via --force-attackers.

    Only turns WITH a combat event are pinned: the event is emitted only when combat dealt damage,
    so "no event" cannot distinguish "did not attack" from "attacked for 0" -- and the final
    lethal swing often has no later frame to carry its event at all. Unpinned turns declare
    naturally, exactly as before."""
    by_turn = {}
    for d in decisions:
        for ev in (d.get("decision", {}).get("events") or []):
            if ev.get("kind") != "combat" or "attacked: " not in ev.get("text", ""):
                continue
            body = ev["text"].split("attacked: ", 1)[1].rsplit(" — ", 1)[0]
            body = re.sub(r" \+ \d+ \(attack triggers\)$", "", body)
            # Attackers are "Name (power)" joined by ", "; split on '), ' because names themselves
            # can carry commas ("Oko, Thief of Crowns (3)"), then strip the power suffix.
            names = [re.sub(r" \(\d+\)?$", "", piece) for piece in body.split("), ")]
            by_turn[_tkey(ev)] = names
    return by_turn


def recorded_tap_prefs(decisions):
    """(turn, phase, main_ordinal) -> CARD NUMBERS the recording's committed plan TAPPED in that main phase,
    read from the tapped-delta between two consecutive same-(turn, phase) main_phase frames (the
    engine re-prompts after committing a line, so the pair brackets exactly that line's payment
    and activations). Which sources pay is engine-automatic, and no static tap order reproduces
    every recording -- FiveColour s13_gi12's T4 spent Deathrite and KEPT Bloom Tender (its
    multi-yield paid the post-combat casts) while s9_gi8's T3 needed Deathrite spared (its
    graveyard fuel paid T4) -- so where the recording witnessed the taps, --tap-pref pins them.
    Restricted to permanents already present in the FIRST frame (a fetched land arriving tapped
    between the frames is an ETB state, not a payment tap). Turns/phases without a pair replay on
    the engine's own order, exactly as before.

    Keyed PER PAIR by the FIRST frame's main_ordinal -- the ordinal of the decision whose
    committed line the delta brackets -- so the engine prefers each payment's own witnessed
    sources only (--tap-pref "turn:phase:ordinal:idxs"). The old turn-aggregated key was
    payment-BLIND and broke Fluctuator s10_gi9: the recording tapped Canyon Slough for the
    Fluctuator and Fetid Pools only LATER for Unearth, and the merged pref spent both on the
    first {2}, stranding the recorded Unearth's {B}. A pair whose first frame carries no
    main_ordinal (a reference that predates the field) falls back to the wildcard -1 =
    phase-wide, the historical behaviour."""
    prefs = {}
    prev = None
    # Sources seen TAPPED on the sub-decision frames between the pair (a target, a sacrifice): a
    # source that tapped and then LEFT before the closing frame (the Mountain that paid Shard Volley
    # and was then sacrificed to it, burn s21_gi20) is a payment tap the closing frame cannot show.
    between = set()
    # Sources an EFFECT tapped between the pair, not a payment: a `target` sub-decision whose ability
    # TAPS its target ("tap (draw a card)" -- Guild Summit's ETB) and whose chosen target is one of OUR
    # permanents, untapped at that sub-decision. The closing frame shows it tapped exactly like a paid
    # source, so without this it was pinned as one, and a pin outranks every unpinned source: on
    # Maze_s_End/claude_s12345681_gi12345680 T3 the human paid Guild Summit with Dimir Guildgate +
    # Manor Gate + Maze's End and then had Summit tap Thran Portal; the pref {Dimir, Manor, Maze's
    # End, Thran Portal} let the payer spend Thran Portal (1 life) instead of Manor Gate, so Summit's
    # recorded target was gone -- an ENUM-GAP that was the checker's, not the engine's (2026-11-19).
    effect_tapped = set()
    for d in decisions:
        dec = d.get("decision", {})
        if dec.get("type") != "main_phase":
            between |= {p["num"] for p in (dec.get("me") or {}).get("battlefield", [])
                        if isinstance(p.get("num"), int) and p.get("tapped")}
            if dec.get("type") == "target" and re.match(r"tap(ped)?\b", str(dec.get("loyalty", ""))):
                untapped_by_idx = {p.get("idx"): p["num"]
                                   for p in (dec.get("me") or {}).get("battlefield", [])
                                   if isinstance(p.get("num"), int) and not p.get("tapped")}
                ch = d.get("chosen")
                for o in dec.get("options") or []:
                    if o.get("index") == ch or (isinstance(ch, list) and o.get("index") in ch):
                        for t in o.get("targets") or []:
                            if t.get("kind") == "permanent" and t.get("index") in untapped_by_idx:
                                effect_tapped.add(untapped_by_idx[t["index"]])
            continue
        if prev is not None and _tkey(prev) == _tkey(dec) \
                and prev.get("phase") == dec.get("phase"):
            # By CARD NUMBER, not battlefield position: `idx` is a slot in a vector that is rebuilt
            # when a permanent LEAVES between the two frames (a sac-land paid as Shard Volley's
            # additional cost, Blighted Steppe sacrificed), and every later slot then shifts down
            # by one, so an idx delta named permanents that never tapped and dropped ones that
            # did. burn s21_gi20 pinned Swiftspear + Eidolon; SelesnyaLifegain s15_gi14 pinned
            # Accomplished Alchemist, which then tapped before the lifegain and shrank Genesis
            # Wave's X from 14 to 2 (ref_promote refusals, 2026-10-26).
            def field(fr, want_tapped):
                return {p["num"] for p in fr.get("me", {}).get("battlefield", [])
                        if isinstance(p.get("num"), int)
                        and (bool(p.get("tapped")) or not want_tapped)}
            delta = ((field(dec, True) | between) - field(prev, True)) & field(prev, False)
            # (see the CAST-AND-TAPPED note below: those can carry a pair whose delta is empty)
            _hand = {h.get("num") for h in (prev.get("me", {}).get("hand") or [])
                     if isinstance(h.get("num"), int)}
            _prevn = {p.get("num") for p in prev.get("me", {}).get("battlefield", [])}
            cast_tapped = {p.get("num") for p in dec.get("me", {}).get("battlefield", [])
                           if p.get("tapped") and p.get("num") in _hand and p.get("num") not in _prevn}
            if delta or cast_tapped:
                # Emit the tapped sources by CARD NUMBER, not by the battlefield index they happened to
                # occupy in the recording. An index is a position in a vector the replay rebuilds,
                # so pinning one steers the payer onto whatever now sits in that slot -- on
                # Snow/claude_s4_gi3 `5:pre:1,4,7,9` pinned Snow-Covered Islands where the human had
                # tapped Scrying Sheets, spending the {U} the recorded Frost Augur needed and
                # killing the reference several frames later as an opaque "board differs". Same
                # stale-index class that cost five Mirrorwing references. Copies of a card are
                # interchangeable to a payment, so the name IS the whole recoverable intent.
                nums = set(delta)
                # CAST-AND-TAPPED. A source the line itself CAST from hand and then TAPPED is a payment tap too, and
                # leaving it out is not neutral: a pin outranks every unpinned source, so the pinned
                # lands pay the generic pips the human paid with the new rock and a later coloured pip
                # is stranded. Angels/claude_s5_gi4 T4 (Sol Ring, Youthful Valkyrie, Lightstall
                # Inquisitor off Plains x2 + Seraph Sanctuary): the human paid Youthful's {1} with Sol
                # Ring; pinned without it, both Plains went to Youthful and the Inquisitor's {W} came
                # from Giada, which then could not attack -- T4 win replayed as T5. Only cards that
                # were in the first frame's HAND qualify, so a land FETCHED tapped from the library
                # (an ETB state, the case the first-frame restriction exists for) still never pins.
                nums |= cast_tapped
                nums -= effect_tapped
                if nums:
                    ordinal = prev.get("main_ordinal")
                    if not isinstance(ordinal, int):
                        ordinal = -1
                    key = (_tkey(dec), dec.get("phase"), ordinal)
                    prefs[key] = sorted(set(prefs.get(key, [])) | nums)
        prev = dec
        between = set()
        effect_tapped = set()
    return prefs


def recording_rule_args(ref, orchard_tap=False):
    """Engine flags that make a replay follow the RULES the reference was recorded under, where a
    later rule changed what the same picks do.

    `combat_swap_timing` (2026-10-06..22, USER: Arcanum Wings -> Colossification "should be automatically
    applied in the attack phase rather than the 1st main"): a recording made in that window had a
    human's main-phase swap of a host-tapping Aura onto a would-be attacker MOVED to the combat window.
    Since 2026-10-22 (USER: "it shouldn't lose any options for the user") live play swaps at the queued
    position again, so a STAMPED recording is replayed with --legacy-combat-swap-defer and an unstamped
    one (older, or newer) with nothing -- an OLD recording must never be invalidated by a NEW
    behaviour. Inert on every deck without an Aura-swap card.

    `karoo_float` (2026-10-08, USER on Bruna seed 18: "You just need to float the Green."): from then
    on, in human play, a land a Karoo returns is tapped for mana in response when it can be
    (HumanKarooFloatOn). A recording made before carries no key and was played without that mana, so
    it is replayed with --legacy-karoo-float. Inert on every deck without a Karoo.

    `fetch_activation` (2026-11-05, Modern RW Burn onboarding): Wooded Foothills and Arid Mesa now
    enter the battlefield and search only when activated. Earlier saved games used the immediate
    fetchland collapse, so their same land pick produced different mana and shuffle timing. Replay
    those recordings with --legacy-fetch-immediate; new recordings carry the stamp.

    `opponent_land_model` (2026-11-15): the passive opponent now plays its
    leftmost land and cracks zero-cost fetches for Mill and other land-observing
    decks. Older references used three fixed placeholder lands and no opponent
    fetch searches; replay them with the old model so their saved lines survive.

    `opponent_shuffle_ordinal` (2026-11-17, 2ad8c3d41): from then on the opponent's library shuffles
    (its fetch cracks, Mill's Surgical Extraction / Archive Trap) on their own ordinal, so they no
    longer shift OUR later reshuffles. A recording made before carries no key and was played on the
    one shared search_count, so it replays with --legacy-shared-shuffle-ordinal (Maze's End s2/s7 and
    Mill s2/s6 are shuffle-dead without it). Inert on every game whose opponent never shuffles.
    `fetch_on_play` (2026-11-14, USER: "Human play doesn't need to keep the hold, at least by default"):
    from then on a human-play zero-mana one-life fetch's land drop offers each target (resolved ON PLAY)
    and a hold plan (`(hold: crack later)`, the fetch enters uncracked). A `fetch_activation` recording without the
    stamp was played under the hold (land drop, then a separate crack and its `tutor_etb` pick), so it
    replays with --legacy-human-fetch-hold.

    `pain_defer` (2026-10-08, USER report on Prevent_Damage/claude_s11_gi10: "I had to use the
    manual-tap option"): from then on an auto-tapped payment that funds a lifegain amplifier (Rhox
    Faithmender, Vito, ...) keeps the painful lands for the end-of-main sweep (dmgev::PainDeferEnabled).
    A recording made before carries no key, so its auto-tapped payments are replayed with
    --legacy-pain-pay -- the payment it was actually played with. Inert on every deck without the
    armed damage-event model.

    `gsz_copy_id` (2026-10-08, claude-play sweep s61005): from then on a resolved Green Sun's Zenith
    is shuffled into the library as its CAST COPY (its m_number) on the apply path that human play
    uses, as the executor always did -- Library::ShuffleByKey ranks by m_number, so the old template
    copy (m_number 0) sat at a different depth and changed every later draw. A recording made before
    carries no key and replays with --legacy-gsz-shuffle -- the draws it was actually played with.
    Inert on every deck without Green Sun's Zenith.

    `spell_copy_id` (2026-10-29, Cyclone ledger Q53): from then on the apply path human play uses files a
    resolved instant / sorcery into the graveyard (or a self-exiler into exile) as its CAST COPY, as the executor
    always did, not the template (m_number 0) -- which an Eldrazi's graveyard shuffle dealt back as tied,
    duplicate-number cards. A recording made before carries no key and replays with --legacy-spell-copy.

    `combat_damage_steps` (2026-10-18, CR 510.4): from then on a combat with a first or double striker
    deals damage in two steps, so first-step lifelink reaches Thune / Pridemate / Serra Ascendant's
    30-life threshold before the regular step. A recording made before carries no key and replays with
    --legacy-single-damage-step -- the one summed step it was played with. CritterLifegain/claude_s6_gi5
    (recorded T5) otherwise replays T4. Inert on every deck without a first or double striker.

    `orchard_tap_trigger` (2026-12-08, Coin Flip admission): from then on Forbidden Orchard makes the opponent's
    Spirit only when it is TAPPED for mana (its printed trigger). Before, the engine made one on the Orchard's entry
    and one at each of its controller's turn starts, so a human never tapped an Orchard by hand and some recorded
    lines rely on those Spirits (Blasphemous Act's discount, Soulfire Eruption's targets and the cards it exiles:
    Stuffy_Doll s4/s6, Hinata s1/s2/s4/s9/s10/s11 all broke). Most Orchard references never needed them and replay
    as they are -- and tapping every Orchard up front would spend a land those games used differently (Creature
    Giving s1/s8/s9, Hinata s7). So this one is NOT a blanket rule: `orchard_tap=True` (passed only by
    check_reference's FALLBACK repair, after the plain replay failed) adds --legacy-orchard-turn-tap for an
    unstamped reference, which performs the taps that model stood for, LEGALLY (each Orchard tapped at the start of
    main 1 and as it enters; the mana floats, the trigger makes the Spirit). It does not restore the old free
    Spirits. Inert on every deck without an Orchard.

    `opponent_land_entry` (2026-11-21, ce5866171): from then on the passive opponent's land drop follows each
    land's entry rules (MDFC land faces, Karoo bounce, Lake of the Dead, per-head enters-tapped conditions,
    ETB life, the legend rule per 2HG head). An `opponent_land_model` recording without the stamp was played
    against the old drop (leftmost front-face land, no entry triggers), so it replays with
    --legacy-opponent-land-entry. Creature_Burn/claude_s9_gi8 is the case: its opponent's Gruul Turf now
    bounces a land, so the recorded Price of Progress line no longer wins T4.

    `free_turns` (MTG_FREE_TURNS, docs/design/opponent-lockdown-free-turns.md): a game recorded with the
    free-turn rule on (opening-hand hurdles dealt, rounds credited). A reference without it was played with
    the rule off, so it replays with --legacy-no-free-turns whatever MTG_FREE_TURNS says in the environment.

    `opponent_spawn_land` (MTG_OPP_SPAWN_NEEDS_LAND): a game recorded while a scheduled opponent spawn needed an
    opponent land to appear. A reference without it saw every spawn appear, so it replays with
    --legacy-opponent-spawn-any.

    `opponent_bounce_opening` (MTG_OPP_BOUNCE_OPENING, default on since 2026-11-22): a game whose opponent opening hand
    went through the every-game bounceland rule (all its lands need another land in play -> the rightmost becomes a
    basic). A reference without it was dealt the hand unchanged and replays with --legacy-opponent-bounce-opening."""
    args = ["--legacy-combat-swap-defer"] if ref.get("combat_swap_timing") else []
    if not ref.get("karoo_float"):
        args.append("--legacy-karoo-float")
    if not ref.get("fetch_activation"):
        args.append("--legacy-fetch-immediate")
    elif not ref.get("fetch_on_play"):
        args.append("--legacy-human-fetch-hold")
    if not ref.get("opponent_land_model"):
        args.append("--legacy-passive-opponent-lands")
    if not ref.get("opponent_shuffle_ordinal"):
        args.append("--legacy-shared-shuffle-ordinal")
    if ref.get("opponent_land_model") and not ref.get("opponent_land_entry"):
        args.append("--legacy-opponent-land-entry")
    # DIAGNOSTIC (USER 2026-11-22: list every reference the free-turn rule would change before any is touched):
    # VPC_FREE_TURN_DIAG=1 replays unstamped references UNDER the rule (no --legacy-no-free-turns), and =2 also under
    # the spawn land requirement (no --legacy-opponent-spawn-any) -- what adopting MTG_FREE_TURNS would mean. Never
    # set in a tier; a drift it reports is a list for the USER, not a defect to fix.
    ft_diag = os.environ.get("VPC_FREE_TURN_DIAG", "0")
    if not ref.get("free_turns") and ft_diag not in ("1", "2"):
        args.append("--legacy-no-free-turns")
    if not ref.get("opponent_spawn_land") and ft_diag != "2":
        args.append("--legacy-opponent-spawn-any")
    if not ref.get("opponent_bounce_opening"):
        args.append("--legacy-opponent-bounce-opening")
    if not ref.get("pain_defer"):
        args.append("--legacy-pain-pay")
    if not ref.get("gsz_copy_id"):
        args.append("--legacy-gsz-shuffle")
    if not ref.get("spell_copy_id"):
        args.append("--legacy-spell-copy")
    if not ref.get("cavern_type"):
        args.append("--legacy-cavern-type")
    if not ref.get("combat_damage_steps"):
        args.append("--legacy-single-damage-step")
    if not ref.get("reservoir_manual_activation"):
        args.append("--legacy-reservoir-auto-fire")
    if orchard_tap and not ref.get("orchard_tap_trigger"):
        args.append("--legacy-orchard-turn-tap")
    if ref.get("magus_upkeep_prompt") or any(
        (item.get("decision") or {}).get("source") == "Magus of the Bazaar (upkeep ability)"
        for item in ref.get("decisions", [])
    ):
        args.append("--magus-upkeep-prompt")
    return args


# ---- LEGACY BUYBACK STEP TOKENS (aaf229673, 2026-12-15) ------------------------------------------
#
# Until aaf229673 a mana-buyback cast was a MODE of the plan: the viewer's queued step said only
# `cast=Sprout Swarm`, and the plan the human committed carried the bought-back action
# (`tutor_target: "buyback:mana"`). aaf229673 put buyback on the LINE, the kicker shape: the step token
# now says `cast=Sprout Swarm+buyback`, and TurnSolver's HumanStepMatches treats a bought-back and a
# plain cast of a card with a buyback cost as DIFFERENT steps. So a recorded `--cast-order` pin from
# before that commit names a step that "matches nothing in the committed plan -- it was NOT applied":
# the bought-back cast silently drops out of the turn (Buyback s1_gi0 T5's twenty Sprout Swarms, s2_gi1
# T6's Whispers of the Muse, which then never drew the T7 Island).
#
# The recorded pin carries the human's intent in the PLAN it was committed with, so translate it: the
# k-th `cast=<card>` token of the pin gets `+buyback` iff the k-th action of that card in the recorded
# plan was bought back (the pre-aaf229673 matcher claimed a card's actions in plan order, which is
# exactly that pairing). A token that already says `+buyback` (every recording since aaf229673) is
# left alone, and a recording whose plan bought nothing back passes through unchanged -- so this only
# ever rewrites a pin the current engine would refuse.
_CONVOKE_BODY_SRC = re.compile(r" \(convoke (?:green|generic) #\d+\)$")
_STEP_TAILS = re.compile(r"(\+kickedx\d+|\+kicked|\+adventure|\+buyback|\+facedownup|\+facedown|[#@*]\d+)+$")


def legacy_buyback_cast_order(tokens, recorded_plan):
    if not tokens or not recorded_plan or any("+buyback" in str(t) for t in tokens):
        return tokens
    bought = {}
    for a in recorded_plan.get("actions") or []:
        if a.get("card"):
            bought.setdefault(a["card"], []).append(a.get("tutor_target") == "buyback:mana")
    if not any(any(v) for v in bought.values()):
        return tokens
    out, seen = [], {}
    for t in tokens:
        verb, eq, val = str(t).partition("=")
        if eq and verb == "cast":
            name = _STEP_TAILS.sub("", val)
            k = seen.get(name, 0)
            seen[name] = k + 1
            flags = bought.get(name) or []
            if k < len(flags) and flags[k]:
                t = t + "+buyback"
        out.append(t)
    return out


def _recorded_plan(dec, chosen):
    rec = chosen[0] if isinstance(chosen, list) and chosen else chosen
    if not isinstance(rec, int) or rec < 0:
        return None
    return next((pp for pp in (dec.get("plans") or []) if pp.get("index") == rec), None)


def side_channel_args(decisions, pin_lines=False, ordmap=None):
    """Reconstruct the keyed side-channel args a reference used, so a saved reordered/held game replays
    faithfully: --firebreathe "turn:count", --storage-hold "turn:num:val", --cast-order "ord:A|B" (the
    applied cast order recorded on the main-phase entry), --force-attackers "turn:A|B" (the recorded
    combat's attackers -- see recorded_attackers; pins the engine-automatic declaration to the game
    the human actually saw). All keyed (turn / land# / main-ordinal), so passing the full set for
    every prefix is safe -- the engine applies each only when it reaches that turn/ordinal. Empty
    (a reference recording none of these) => no extra args => identical to before.

    `ordmap` (the walk's ORDINAL REMAP, see OrdinalMap): every main-ordinal KEY below is a RECORDED
    ordinal, and the replay numbers its frames afresh -- so a frame the current engine shows without
    an ordinal (or a recorded one it no longer shows) shifts every later key. Without the remap the
    pins land on the wrong frame, or on none. None = keys as recorded (the historical behaviour)."""
    om = ordmap if ordmap is not None else (lambda o: o)
    fb, sh, co, fe, jt = [], [], [], [], []
    for d in decisions:
        dec = d.get("decision", {})
        t = dec.get("type")
        if t == "firebreathe":
            fb.append(f'{_tkey(dec)}:{int(d["chosen"])}')
        elif t == "jitte":     # -1 = spend as the counters arrive; N >= 0 = exactly N pre-strike
            jt.append(f'{_tkey(dec)}:{int(d["chosen"])}')
        elif t == "storage_hold":
            sh.append(f'{_tkey(dec)}:{dec.get("land_idx")}:{int(d["chosen"])}')
        if t == "main_phase" and d.get("cast_order"):
            _o = dec.get("main_ordinal")
            _o = om(_o) if isinstance(_o, int) and _o >= 0 else _o
            if _o is not None:
                toks = legacy_buyback_cast_order(d["cast_order"], _recorded_plan(dec, d.get("chosen")))
                co.append(f'{_o}:' + "|".join(toks))
        # FULL-ENUM: this frame was re-enumerated with the named cards PINNED into the viewer
        # plan-space valve's keep set (the player's "play it anyway" override for a rules-legal line
        # the valve had dropped). It MUST be reconstructed, NAMES AND ALL: `chosen` is a positional
        # index and the pinned frame's menu differs from the ordinarily-valved one, so replaying
        # without it applies a different line -- the play-drift class. Keyed by main ordinal like
        # --cast-order, so passing the whole set is safe.
        # ...and under `pin_lines` (the RETRY path only), additionally pin THE RECORDED LINE'S OWN
        # CARD NAMES at every main-phase frame, whether or not the player ever used the override.
        # USER 2026-10-03, approving this direction: *"I'm okay with changing the references to use
        # names more as it makes a bit more sense for this kind of thing, though we might still want
        # indices when duplicates are involved."*
        #
        # WHAT IT BUYS, and why the retry needs it. The valve must drop something whenever a frame
        # exceeds its bound, so a recorded line can fall out of the menu for no reason but its own
        # width -- and the retry runs at a DEEPER cut than the viewer's, which makes that likelier,
        # not less. Naming the line puts its groups at the front of the budget (`try_add` never
        # rejects the first group) and its own groups are narrow, so the line survives any bound
        # that fits the line itself. The bound then governs only the rest of the menu, which a
        # replay never reads. Without this the retry would trade a crash for an enumeration gap.
        #
        # OFF BY DEFAULT, and that is not timidity -- `--full-enum` is not a neutral pin. It
        # RE-ENUMERATES the frame a second time (main.cpp ApplyFullEnum) and emits a `search_gap`
        # play event saying the search failed to offer the line. On the retry both are honest and
        # the cost is paid once; applied to every frame of every reference it would double the
        # sweep's enumeration work and write a false search-failure event into every frame. The
        # clean version is a neutral replay-only pin channel in the engine -- see
        # docs/design/reference-repair-2026-10-03.md.
        if pin_lines and t == "main_phase":
            o = dec.get("main_ordinal")
            names = list(d.get("full_enum") or [])
            rec = d.get("chosen")
            rec = rec[0] if isinstance(rec, list) and rec else rec
            if isinstance(rec, int) and rec >= 0:
                # The recorded plan's own content, found by its "index" FIELD exactly as the walk
                # finds it (the writer re-emits a chosen plan that sits beyond the display cap, so
                # this is present even when the saved list is a truncated slice).
                for pp in (dec.get("plans") or []):
                    if pp.get("index") == rec:
                        names += [c for c in (pp.get("casts") or []) if c]
                        break
            # Dedup, preserving order: the spec is a '|'-joined name list per ordinal and a repeated
            # name pins nothing extra. Pipes, not commas -- card names hold commas ("Sram, Senior
            # Edificer"), which is why the side channel was specified this way in the first place.
            seen_n, uniq = set(), []
            for n in names:
                if n not in seen_n:
                    seen_n.add(n); uniq.append(str(n))
            o = om(o) if isinstance(o, int) and o >= 0 else None
            if isinstance(o, int) and o >= 0 and uniq:
                fe.append(f"{o}:" + "|".join(uniq))
        elif t == "main_phase" and d.get("full_enum"):
            o = dec.get("main_ordinal")
            o = om(o) if isinstance(o, int) and o >= 0 else None
            names = d["full_enum"]
            if isinstance(o, int) and o >= 0 and isinstance(names, list) and names:
                fe.append(f"{o}:" + "|".join(str(n) for n in names))
    fa = recorded_attackers(decisions)
    tp = {}
    for (t_, ph_, o_), v_ in recorded_tap_prefs(decisions).items():
        if o_ >= 0:
            o_ = om(o_)
            if o_ is None:
                continue          # the frame it paid in no longer carries an ordinal: nothing to pin
        tp[(t_, ph_, o_)] = sorted(set(tp.get((t_, ph_, o_), [])) | set(v_))
    extra = []
    if fb:
        extra += ["--firebreathe", ",".join(fb)]
    if jt:
        extra += ["--jitte", ",".join(jt)]
    if sh:
        extra += ["--storage-hold", ",".join(sh)]
    if co:
        extra += ["--cast-order", ";".join(co)]
    if fe:
        extra += ["--full-enum", ";".join(fe)]
    if fa:
        extra += ["--force-attackers",
                  ";".join(f"{t}:" + "|".join(ns) for t, ns in sorted(fa.items()))]
    if tp:
        # 4-field ordinal-scoped form (see recorded_tap_prefs / ParseTapPrefSpec); ordinal -1
        # (a reference predating main_ordinal) emits the legacy 3-field phase-wide entry.
        extra += ["--tap-pref",
                  ";".join(f"{t}:{'post' if ph == 'post_main' else 'pre'}:"
                           + (f"{o}:" if o >= 0 else "")
                           + ",".join(str(i) for i in idxs)
                           for (t, ph, o), idxs in sorted(tp.items()))]
    return extra


class OrdinalMap:
    """RECORDED main_ordinal -> the REPLAY's main_ordinal, learned as the walk aligns frames.

    Every ordinal-keyed side channel (--cast-order, --full-enum, --tap-pref) carries the ordinal the
    RECORDING numbered its frame with, but the engine numbers frames afresh on every replay. When a
    recorded frame comes back WITHOUT an ordinal (the 2026-09-04 rule: a pass-only frame the engine
    shows only so the human can look at the board takes none) -- or a frame is inserted or vanishes
    -- every later key points one frame off and the pins land on the wrong frame or on none.
    StompySurprise/v1-arborelf-worldspine4/claude_s11_gi10: the recorded T4 frame after Natural Order
    offered an (unpayable) Worldly Tutor and took ordinal 7; the engine now offers nothing there, so
    it is pass-only and ordinal-less, the T5/T6 tap pins (8, 11) addressed frames 7/10 by their old
    numbers, the T6 Turntimber Symbiosis payment ran unpinned, tapped Wirewood Lodge as a plain land
    and the recorded Lodge activation could no longer be offered (BOARD-DIVERGED).

    Anchoring on CONTENT, as the reference-replay rule requires: a frame's identity is established by
    the walk's alignment, and the ordinal is just a label to be translated. Each aligned frame's own
    pick (and the payment its pins steer) is applied only AFTER that frame has been aligned, so the
    exact mapping is always known in time for the frame it matters to. Unmapped (not yet reached)
    ordinals are shifted by the latest known offset so they cannot collide with a reached frame."""

    def __init__(self):
        self.m = {}

    def learn(self, rec, cur):
        """True when this changes the map (so the side channel must be rebuilt)."""
        if not isinstance(rec, int) or rec < 0:
            return False
        cur = cur if isinstance(cur, int) and cur >= 0 else None
        if rec in self.m and self.m[rec] == cur:
            return False
        before = self(rec)
        self.m[rec] = cur
        # Rebuild only when something actually moved: this key, or (via the offset) a later one.
        return before != cur or any(self.m[k] != k for k in self.m)

    def __call__(self, o):
        if o in self.m:
            return self.m[o]
        off = 0
        lower = [k for k in self.m if k < o]
        for k in sorted(lower, reverse=True):
            if self.m[k] is not None:
                off = self.m[k] - k
                # recorded ordinals between k and o that mapped to NOTHING consumed no replay ordinal
                off -= sum(1 for j in lower if j > k and self.m[j] is None)
                break
        else:
            off = -sum(1 for j in lower if self.m[j] is None)
        return o + off


def force_arg(ref):
    """Build --force-mulligan "<count>:<n1,n2,...>" from a reference's recorded mulligan, so the
    replay reconstructs the exact opening hand regardless of the current keep/bottoming heuristic.
    None when the reference predates mulligan recording (then the engine's live mulligan is used)."""
    m = ref.get("mulligan")
    if m is None:
        return None
    return f'{m.get("count", 0)}:' + ",".join(str(n) for n in m.get("bottom", []))


def replay(deck, prof, seed, gi, choices, force=None, extra=None, max_turns=8, valve=None):
    """One stateless --claude-play invocation with the GUI's params (depth 0,
    no --reveal). `extra` carries reconstructed keyed side-channel args (--firebreathe /
    --storage-hold / --cast-order); safe for every prefix (keyed, applied only when reached).
    max_turns must cover the reference's recorded win turn, else a real saved win (e.g. the
    Hinata T9 game) can never replay. Returns (exit_code, stdout)."""
    # Uncapped plan list: recorded references index into the FULL enumerated plan list, and the
    # stale-index repair content-matches against the emitted "plans" array -- the viewer's display
    # cap (MTG_PLAY_PLANS_CAP, default 200; ENOBUFS fix) would make any recorded pick beyond the
    # cap look unrepairable and read as play-drift (FiveColour s8 gi7 records index 304).
    # `valve` (retry only): a SMALLER plan-space bound than the viewer's own 65,536 POSITIONS.
    # Uncapped EMISSION of a valve-sized frame is what used to take this checker down -- one
    # position yields several plans, so a KittyEquipment v2 T3 frame materialises ~420k plans,
    # measured 3.22 GB against the 4 GB MTG_REPLAY_AS_CAP_MB ulimit. That surfaced as
    # `std::bad_alloc` and TWO permanently un-replayed references (claude_s2_gi1, claude_s8_gi7).
    #
    # DO NOT "FIX" THAT BY RAISING THE ULIMIT. The cap is there because the unbounded version killed
    # the user's session (docs/design/claude-play-unprune-blowup.md).
    #
    # None on the first attempt, so a reference that already replays sees the viewer's own bound and
    # cannot change class because of this knob.
    args, env = _replay_argv_env(deck, prof, seed, gi, choices, force, extra, max_turns, valve)
    p = subprocess.run(capped(args), capture_output=True, text=True, env=env)
    return p.returncode, p.stdout + p.stderr


def _replay_argv_env(deck, prof, seed, gi, choices, force, extra, max_turns, valve):
    """The exact argv + env replay() would use (shared, so the two routes cannot drift)."""
    args = [MTG, deck, "--claude-play", "--seed", str(seed), "--game-index", str(gi),
            "--max-turns", str(max_turns), "--depth", "0", "--profile", prof,
            "--choices", ",".join(str(c) for c in choices)]
    if force is not None:
        args += ["--force-mulligan", force]
    if extra:
        args += extra
    # VPC_SEARCH_DEFAULTS=1 (diagnostic, default off): replay with the play viewer's --search-defaults, so the
    # sweep can show that the viewer's search-backed Ponder / Preordain / Brainstorm defaults move no reference
    # (a recorded pick never reads a default; only an unrecorded frame answered by engine_default could).
    if os.environ.get("VPC_SEARCH_DEFAULTS", "0") == "1":
        args += ["--search-defaults"]
    env = dict(os.environ, MTG_PLAY_PLANS_CAP="0")
    if valve:
        env["MTG_VIEWER_PLAN_CAP_POSITIONS"] = str(valve)
    return args, env


# INTERACTIVE REPLAY (MTG_REPLAY_INTERACTIVE, default ON; =0 restores the stateless respawn chain).
#
# WHERE THE SWEEP'S TIME WENT. The walk below asks the engine for one decision per step, and the
# stateless protocol answers each by re-simulating the WHOLE pick prefix in a fresh process -- so a
# reference with N decisions costs O(N^2) frame enumerations. A Kitty_Equipment reference (hundreds of
# decisions, wide equip fans emitted uncapped) cost 700-1,560 s apiece, and the 837-reference sweep
# summed to ~360 core-minutes: half as much CPU as the regression tier's whole game batch, and its
# single slowest reference (~26 min) was the serial tail the tier waited on (2026-11-14 measurement).
#
# The play viewer solved the same problem with `--interactive` (tools/play/server.js "INTERACTIVE
# PREFIX-CACHE"): one persistent child per game, parked on stdin after each decision, resumed with the
# next picks. It runs the identical chooser path, so its frames are byte-identical to a stateless
# replay of the same prefix (test/interactive_parity_check.py). Same rule as the viewer: the child
# serves only the HAPPY path -- a well-formed decision block, or a clean exit with a result / a
# side-channel prompt. ANYTHING else (a non-extending prefix, changed side-channel argv, a child
# death, an "Error:" line, a malformed block) kills the child and answers THAT step with the
# stateless replay(), which stays the source of truth. So a verdict can only differ from the
# stateless sweep if the parity claim itself is broken -- which the full-corpus A/B checks
# (identical verdict lines old vs new, 2026-11-14).
INTERACTIVE_REPLAY = os.environ.get("MTG_REPLAY_INTERACTIVE", "1") != "0"
_DEC_END = b"<<<END_DECISION>>>"
_replay_stats = collections.Counter()
_replay_stats_lock = threading.Lock()


class _ReplaySession:
    """At most one live --interactive child for one reference walk. replay() semantics exactly."""

    def __init__(self):
        self.child = None
        self.key = None
        self.sent = []
        self.buf = bytearray()
        self.pos = 0          # stdout offset where the next step's output starts
        self.errf = None
        self.err_pos = 0
        self.last = None      # (rc, out) of the step the child is parked on

    def close(self):
        if self.child is not None:
            try:
                self.child.kill()
            except OSError:
                pass
            try:
                self.child.wait()
            except OSError:
                pass
            for f in (self.child.stdin, self.child.stdout):
                try:
                    f.close()
                except OSError:
                    pass
        if self.errf is not None:
            try:
                self.errf.close()
            except OSError:
                pass
        self.child = self.errf = self.key = self.last = None
        self.sent, self.buf, self.pos, self.err_pos = [], bytearray(), 0, 0

    def _stderr_has_error(self):
        """Whether the child's stderr so far holds "Error:" -- scanned INCREMENTALLY (the stateless
        route sees the whole of it in every step's output, so a hit anywhere is a hit)."""
        # pread, never seek: the child shares this file's OFFSET (one open file description), so
        # moving it would make the child's next write land over earlier bytes.
        fd = self.errf.fileno()
        start = max(0, self.err_pos - 8)
        size = os.fstat(fd).st_size
        data = os.pread(fd, max(0, size - start), start) if size > start else b""
        self.err_pos = max(self.err_pos, size)
        return b"Error:" in data

    def _read_step(self):
        """-> (rc, out) for the frame the child reaches next, or None (anything unusual)."""
        fd = self.child.stdout.fileno()
        scan = self.pos
        while True:
            end = self.buf.find(_DEC_END, scan)
            if end >= 0:
                end += len(_DEC_END)
                chunk = bytes(self.buf[self.pos:end]).decode("utf-8", "replace")
                del self.buf[:end]                      # a wide frame is ~100s of MB: keep none
                self.pos = 0
                # Only the walk's "Error:" test reads beyond the frame, and it is answered here; on
                # any hit the step goes to the stateless replay, which reports it verbatim.
                if "Error:" in chunk or self._stderr_has_error() or not DEC_RE.search(chunk):
                    return None
                return 70, chunk
            # Only the tail can complete a marker split across reads: never rescan the whole frame.
            scan = max(self.pos, len(self.buf) - len(_DEC_END) + 1)
            data = os.read(fd, 1 << 20)
            if not data:
                break
            self.buf += data
        rc = self.child.wait()
        chunk = bytes(self.buf[self.pos:]).decode("utf-8", "replace")
        if "Error:" in chunk or self._stderr_has_error():
            return None
        if rc == 0 and RES_RE.search(chunk):
            return 0, chunk
        if rc == 70 and DEC_RE.search(chunk):
            return 70, chunk         # a side-channel PROMPT frame exits 70 by design
        return None

    def replay(self, deck, prof, seed, gi, choices, force=None, extra=None, max_turns=8, valve=None):
        if not INTERACTIVE_REPLAY:
            return replay(deck, prof, seed, gi, choices, force, extra, max_turns, valve)
        with _replay_stats_lock:
            _replay_stats["steps"] += 1
        choices = [int(c) for c in choices]
        key = (deck, prof, seed, gi, force, tuple(extra or ()), max_turns, valve)
        r = None
        if (self.child is not None and self.child.returncode is None and self.key == key
                and len(choices) >= len(self.sent) and choices[:len(self.sent)] == self.sent):
            delta = choices[len(self.sent):]
            if not delta:
                return self.last
            try:
                self.child.stdin.write((",".join(str(c) for c in delta) + "\n").encode())
                self.child.stdin.flush()
                r = self._read_step()
            except OSError:
                r = None
        else:
            self.close()
            args, env = _replay_argv_env(deck, prof, seed, gi, choices, force, extra, max_turns,
                                         valve)
            self.errf = tempfile.TemporaryFile()
            try:
                self.child = subprocess.Popen(capped(args + ["--interactive"]), env=env,
                                              stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                              stderr=self.errf, bufsize=0)
                self.key = key
                r = self._read_step()
            except OSError:
                r = None
        if r is None or r[0] != 70 or self.child is None or self.child.returncode is not None:
            # Terminal, side-channel exit, or anything unusual: no live child to keep.
            self.close()
        if r is None:
            with _replay_stats_lock:
                _replay_stats["fallbacks"] += 1
            return replay(deck, prof, seed, gi, choices, force, extra, max_turns, valve)
        if self.child is not None:
            self.sent, self.last = choices, r
        return r


def remap_candidate_index(choice, recorded, current):
    """Re-anchor a candidate by name while retaining its published choice index.

    Some prompts reserve 0 for decline and publish candidates at indices 1..N. Their list
    positions are not the values --choices consumes. Keep the old index when its card is still
    there, and use the new candidate's index when the provider reordered the list.
    """
    if choice < 0:
        return choice
    rec_by_idx = {c.get("index", i): c.get("name") for i, c in enumerate(recorded)}
    name = rec_by_idx.get(choice)
    if name is None:
        return choice
    cur_by_idx = {c.get("index", i): c.get("name") for i, c in enumerate(current)}
    if cur_by_idx.get(choice) == name:
        return choice
    for i, c in enumerate(current):
        if c.get("name") == name:
            return c.get("index", i)
    return choice


def _tkey(d):
    """THE TURN KEY: turns TAKEN. A decision / event carries `turn` (the ROUND -- extra turns do not
    count toward the turn count, USER 2026-10-26) and, once an extra turn has been taken (Emrakul),
    `turn_seq`. Anything meaning "the same turn" -- and the per-turn replay specs, which the engine keys
    on turns taken -- uses this. Absent turn_seq (every reference without an extra turn): `turn`, so
    those replay byte-identically."""
    v = d.get("turn_seq") if isinstance(d, dict) else None
    return v if v is not None else (d.get("turn") if isinstance(d, dict) else None)

REQUIRED_DECISION_KEYS = {"decision_index", "type", "turn"}


def hand_names(hand):
    return sorted(c.get("name", "") for c in hand)


def frame_ident(d):
    """WHAT a decision frame is, independent of which option was picked. Alignment is done on
    this, never on stream position: position is what made references fragile (a decision point
    added later shifts every downstream pick; see the module docstring).

    `phase` is part of the identity, and load-bearing. Without it a turn's PRE-combat and
    POST-combat main phases share an ident, so an extra pre-combat frame (the engine now re-prompts
    after every committed line rather than ending the phase) aligned with the recorded POST-combat
    pick and tried to play it a phase early -- reported as a bogus ENUM-GAP ("recorded plan 'cast:
    Light Up the Stage' no longer enumerated", nplans 5->2, hand identical) or as play-drift on the
    decks with a real second main. They are different decisions; identity must say so."""
    return (d.get("type"), _tkey(d), d.get("phase"), d.get("source"))


def legacy_blaze_player_stage(current, recorded):
    """A saved one-step Blaze creature pick now follows a new player pick."""
    if current.get("type") != "target" or current.get("source") != "Searing Blaze":
        return False
    if frame_ident(current) != frame_ident(recorded):
        return False
    def kinds(frame):
        return {target.get("kind") for option in frame.get("options") or []
                for target in option.get("targets") or []}
    return kinds(current) == {"player"} and kinds(recorded) == {"permanent"}


def plan_key(p):
    """Content identity of a plan, independent of its index: the land played plus the multiset of
    casts. Used as the order-insensitive fallback behind an exact `summary` match."""
    return (p.get("land"), tuple(sorted(p.get("casts") or [])))


def plan_key_sans_pay_sac(p):
    """§2a compat key (see TREASURE_PAY_COMPAT): the recorded plan's identity with its Treasure-sac
    entries removed -- one cast instance per recorded sac ACTION (a plan can crack several). None
    when the plan has no such action (then this tier adds nothing over plan_key)."""
    sacs = [a.get("card") for a in (p.get("actions") or []) if is_implicit_pay_sac(a)]
    if not sacs:
        return None
    casts = list(p.get("casts") or [])
    for name in sacs:
        if name in casts:
            casts.remove(name)
    return (p.get("land"), tuple(sorted(casts)))


def action_sig(a):
    """Stable identity of ONE plan action: every variant-deciding field the emission records
    (X, tutor target, phyrexian / twobrid payment, pod victim, activation verb, ...). Missing keys read
    as defaults so an older recording with fewer fields still matches a newer emission.
    Serialised to a string so signatures sort/compare safely across None/str/int."""
    return "|".join(str(a.get(k, d)) for k, d in (
        ("card", ""), ("x", 0), ("tutor_target", ""), ("phyrexian_life", 0),
        ("pod_victim", 0), ("activate", False), ("verb", ""), ("sacout", False),
        ("enchant_target", ""), ("bestow", False), ("evoke", False),
        ("landsedge", 0), ("dig", False), ("blink_target_name", ""),
        ("twobrid_colored", 0),
        # Remand riding this cast (Action::remand_by, 2026-10-17): "cast X" and "cast X, Remand it"
        # are different actions. Absent = "" in every older recording, i.e. the plain cast.
        ("remand_by", "")))


def actions_key(p):
    """Order-insensitive multiset of a plan's action signatures."""
    return tuple(sorted(action_sig(a) for a in (p.get("actions") or [])))


# Board fingerprint for divergence detection: the multiset of (permanent name, tapped). Tap state
# is IN it deliberately -- an upstream payment that tapped a different source is exactly the class
# of divergence that kills a recorded line while leaving the hand untouched.
def board_key(state):
    return sorted((pp.get("name"), bool(pp.get("tapped")))
                  for pp in state.get("me", {}).get("battlefield", []))


# ---- MDFC LAND FACE, RESOLVED BY NAME --------------------------------------------------------
#
# A modal double-faced land is ONE card with two faces that produce different colours (Auras plays
# 'Branchloft Pathway // Boulderloft Pathway': {G} front, {W} back). In every zone but the
# battlefield a DFC *is* its front face (CR 712.2), so `land_to_play` holds the FRONT name for both
# and the two plans used to serialise byte-identically -- the defect SummarizePlan now annotates
# ("land=Branchloft Pathway -> Boulderloft Pathway (back face)", main.cpp, found by seven
# independent claude-play agents each reporting the faces as indistinguishable menu entries).
#
# THAT FIX IS WHAT BROKE THE TWO AURAS REFERENCES, and the mechanism is worth stating because it is
# counter-intuitive: before it, both faces shared one summary, so `find_plan`'s summary tier
# returned BOTH and `recorded_index` -- the duplicate tiebreaker -- picked the recorded face. After
# it, the recorded (un-annotated) summary matches the FRONT plan *uniquely*, so the tiebreaker is
# never consulted and the replay silently commits the manabase to the wrong COLOUR: 'Boulderloft
# Pathway' became 'Branchloft Pathway' and every downstream {W}{W} cast starved. Reported as
# board-diverged several frames later, which names the symptom and not the cause.
#
# So resolve the face the way the USER asked references to be resolved (2026-10-03: *"changing the
# references to use names ... though we might still want indices when duplicates are involved"*):
# by NAME, out of the reference's own record. The reference does not store the face it chose -- but
# it stores the BOARD at every later frame, and a land that entered as its back face is sitting
# there UNDER THE BACK FACE'S NAME. That is the intent, index-free and immune to enumeration drift.
_BACK_FACE_RE = re.compile(r" -> ([^;]*?) \(back face\)")


def summary_sans_face(s):
    """A plan summary with the back-face annotation removed -- i.e. in the form a reference saved
    before the annotation existed. Lets a legacy recording match BOTH of today's faces, so the face
    itself is chosen by intent (below) rather than by which summary happens to still match."""
    return _BACK_FACE_RE.sub("", s or "")


def plan_back_face(p):
    """The back-face land name a plan plays, or None when it plays a front face / no MDFC land."""
    m = _BACK_FACE_RE.search((p.get("summary") or "").split(";")[0])
    return m.group(1) if m else None


def mdfc_face_intent(kept, ri, land_name):
    """Which FACE of `land_name` the reference's recorded line actually played, read off the
    reference's own later boards. Returns the BACK-face card name, "" for the front face, or None
    when it is not recoverable -- and the three-way answer is deliberate: None must leave the
    existing index-tiebreak behaviour alone, because defaulting an unknown to "front" would rewrite
    a reference whose face we simply could not read (the last frame of a game has no successor)."""
    rd = kept[ri].get("decision") or {}
    backs = set(n for n in (rd.get("mdfc_backs") or ()) if n)
    if not backs or not land_name:
        return None                      # no MDFC land / no land in the plan: nothing to resolve
    before = {pp.get("name") for pp in rd.get("me", {}).get("battlefield", [])}
    for rec in kept[ri + 1:]:
        nd = rec.get("decision") or {}
        bf = nd.get("me", {}).get("battlefield")
        if not bf:
            continue                     # an auxiliary frame that carries no board
        added = {pp.get("name") for pp in bf} - before
        hit = sorted(added & backs)
        if hit:
            return hit[0]                # entered under its BACK name => the back face was played
        # The FRONT name having entered is positive evidence for the front face. Anything else
        # (only the turn's creatures entered, or the board is unchanged) is NOT: say so with None
        # and let the recorded index keep deciding, exactly as it did before this tier existed.
        return "" if land_name in added else None
    return None


def fetch_intent(recorded, kept, ri):
    """Which land the recorded line's FETCHLAND found, as a set of candidate names, or None.

    Plans that differ only in the fetch target are identical in every field a legacy reference
    recorded (summary, land, casts, actions), so find_plan used to take the first such variant; an
    unrelated reorder of the variant list then fetched the wrong land (Creature_Giving s1_gi0, T3
    Windswept Heath, after the 2026-10-06 tutor-ranking change: the Forest Crop Rotation sacrifices
    was never fetched -> ENUM-GAP). A recording that carries `fetch_target` answers directly;
    otherwise the intent is read off the reference's own next board -- the fetched land is sitting
    there (the fetchland itself was sacrificed). Same principle as mdfc_face_intent: by NAME, out
    of the reference's own record, never by the index the variant used to have."""
    if recorded.get("fetch_target"):
        return {recorded["fetch_target"]}
    if not recorded.get("land"):
        return None
    rd = kept[ri].get("decision") or {}
    before = {pp.get("name") for pp in rd.get("me", {}).get("battlefield", [])}
    for rec in kept[ri + 1:]:
        nd = rec.get("decision") or {}
        bf = nd.get("me", {}).get("battlefield")
        if not bf:
            continue
        added = {pp.get("name") for pp in bf if pp.get("is_land")} - before
        return added or None
    return None


# Only a TARGET label ("→ Name #N") -- never a legacy "blink #0" spawn reference, which has its own tier.
_COPY_LABEL = re.compile(r"(→ [^→;#]*?) #\d+(?=,|;|$)")
_KICK_LABEL = re.compile(r" \(kicked(?: x\d+)?\)")


def _strip_copy_labels(summary):
    """A plan summary with the per-copy target suffix (" #1") removed; None for no summary."""
    if not isinstance(summary, str):
        return None
    return _COPY_LABEL.sub(r"\1", summary)


def _strip_new_plan_labels(summary):
    """Old viewer summaries predate the cast's kicked annotation."""
    if not isinstance(summary, str):
        return None
    return _strip_copy_labels(_KICK_LABEL.sub("", summary))


def _kicked_casts(plan):
    return tuple(sorted((a.get("card"), bool(a.get("kicked")))
                        for a in (plan.get("actions") or []) if "kicked" in a))


def _kick_counts(plan):
    """(card, times kicked) per multikicked cast that states its count; () for a recording from before the field."""
    return tuple(sorted((a.get("card"), a["kick_count"])
                        for a in (plan.get("actions") or []) if "kick_count" in a))


def find_plan(recorded, plans, recorded_index=None, prefer=None, mdfc_face=None):
    """Index of `recorded` in the current `plans`, or None. Exact summary first (keeps cast-order
    variants distinct), then land+casts (tolerates a summary-format change or a dropped order
    variant). This is how a recorded pick survives an enumeration change: the reference stores WHAT
    it chose, so the index it was stored under is recoverable rather than load-bearing.
    (Shared with scripts/ref_line_replay.py, which imports it from here.)

    Deliberately NO casts-only/any-land tier: for a shuffle-moved hand the substituted land is a
    different hidden choice (a fetch fetches something else, a shock pays differently), the
    substitutions compound turn over turn, and the measured result is a false loss rather than a
    recovery. A reference that played a post-shuffle draw is dead (see
    docs/design/antilife-reference-shuffle-alignment.md); the checker's job is to SAY so, not to
    approximate the line.

    recorded_index: when several current plans MATCH equally, prefer this index. Plans can be
    visibly IDENTICAL yet distinct -- an MDFC land's two faces ('Branchloft Pathway' {G} vs its
    Boulderloft {W} back) emit the same summary and land name, and only the index separates them.
    Auras s3_gi2 records pick 2 of two identical 'Branchloft' summaries; taking the FIRST match
    silently flips the face to {G} and starves every downstream {W}{W} cast.

    prefer: optional predicate over a plan. When a SUB-DECISION that used to be asked at resolution
    becomes a plan VARIANT, the variants share a summary and a cast multiset -- they are identical
    by every key above -- so `hits` holds all of them and the first-match rule silently picks one.
    That is not a tie: the reference recorded the human's answer, just in a different frame. The
    caller reconstructs the intent from the reference's own later frames and passes it here, and it
    is applied BEFORE recorded_index (whose meaning is an index into the OLD, shorter list, so it
    cannot address a variant that did not exist when the reference was saved)."""
    if recorded is None:
        return None
    hits = [i for i, p in enumerate(plans) if p.get("summary") == recorded.get("summary")]
    # The old summary for a KICKED cast can now match the current UNKICKED
    # plan exactly, hiding the kicked variant before the action tie-breaker.
    # Widen by just the new annotation when the reference recorded the cast's
    # kicked bit, then recover that explicit choice. Morph s3_gi2 T4 records
    # kicked Vines before Berserk; the unkicked twin loses instead of killing.
    rec_kicked = _kicked_casts(recorded)
    if rec_kicked:
        want_s = _strip_new_plan_labels(recorded.get("summary"))
        same = [i for i, p in enumerate(plans)
                if _strip_new_plan_labels(p.get("summary")) == want_s]
        if len(same) > 1 and len({_kicked_casts(plans[i]) for i in same}) > 1:
            by_kick = [i for i in same if _kicked_casts(plans[i]) == rec_kicked]
            if by_kick:
                hits = by_kick
                # HOW MANY TIMES is part of the recorded choice too: with x7 newly offered beside the recorded x6,
                # the widened set held both and the first one won (Wellwisher_Elves s9_gi8 T4, 2027-01-02).
                rec_counts = _kick_counts(recorded)
                if rec_counts:
                    by_count = [i for i in by_kick if _kick_counts(plans[i]) == rec_counts]
                    if by_count:
                        hits = by_count
    # MDFC FACE TIER (see mdfc_face_intent). Runs BEFORE everything else, and it has to: the
    # back-face annotation makes a legacy recording match the FRONT plan uniquely, so by the time
    # any tiebreaker runs there is nothing left to break. Widen to both faces by comparing summaries
    # with the annotation stripped, then let the recorded intent choose the face by NAME. Inert
    # unless the widening actually finds two faces AND the intent is known -- a deck with no MDFC
    # land, or a reference whose face is unreadable, resolves exactly as before.
    if mdfc_face is not None:
        want_s = summary_sans_face(recorded.get("summary"))
        same = [i for i, p in enumerate(plans)
                if summary_sans_face(p.get("summary")) == want_s]
        if len(same) > 1 and len({plan_back_face(plans[i]) for i in same}) > 1:
            by_face = [i for i in same if (plan_back_face(plans[i]) or "") == mdfc_face]
            if by_face:
                hits = by_face
    if not hits:
        # COPY-LABEL TIER (ordered). A trick target's summary label grew a per-copy suffix
        # ("→ Zada, Hedron Grinder #1") once a second copy of the card can be on the board or in hand
        # -- a NEW display field, which must not invalidate an OLD recording. Compare summaries with
        # the suffix stripped BEFORE the order-insensitive (land, casts) tier, because that tier
        # cannot tell cast-order variants apart: Mirrorwing_Dragon/v1-twinflame-anger/claude_s29_gi28
        # T4 recorded "Ignoble Hierarch, Expedite → Zada", fell through to (land, casts), and hits[0]
        # was "Expedite → Zada #1, Ignoble Hierarch" -- Expedite resolved before the Hierarch was on
        # the battlefield, Zada had no second creature to copy it onto, the copy's draw never
        # happened and the next turn read as a "shuffle-dead" hand.
        want_s = _strip_copy_labels(recorded.get("summary"))
        if want_s:
            hits = [i for i, p in enumerate(plans) if _strip_copy_labels(p.get("summary")) == want_s]
    if not hits:
        # A kicked cast's summary gained a lowercase annotation. Keep the
        # recorded cast ORDER before falling through to the cast-multiset tier;
        # Morph s3_gi2 needs kicked Vines before Berserk on its lethal turn.
        want_s = _strip_new_plan_labels(recorded.get("summary"))
        if want_s:
            hits = [i for i, p in enumerate(plans)
                    if _strip_new_plan_labels(p.get("summary")) == want_s]
    if not hits:
        want = plan_key(recorded)
        hits = [i for i, p in enumerate(plans) if plan_key(p) == want]
        # ...and when that order-insensitive tier returns several CAST ORDERS, keep the recorded one.
        # The order is part of the line (it decides what is on the battlefield when each spell
        # resolves); it is only the summary TEXT that is allowed to have changed.
        if len(hits) > 1 and recorded.get("casts"):
            same_order = [i for i in hits
                          if list(plans[i].get("casts") or []) == list(recorded.get("casts") or [])]
            if same_order:
                hits = same_order
    if not hits:
        # §2a compat tier (Treasures under TREASURE_PAY_COMPAT; the on-demand cracks always): the recorded plan's Treasure-sac actions are implicit payment now, so
        # match the plan MINUS them. The sac colour is re-derived by the payment solver, the same
        # way a stale index is re-derived by content.
        want = plan_key_sans_pay_sac(recorded)
        if want is not None:
            hits = [i for i, p in enumerate(plans) if plan_key(p) == want]
    # LEGACY PSEUDO-SPAWN TARGET (2026-09-16). Until this date the passive opponent's scheduled
    # creatures all carried card number 0, so a recorded blink of one reads blink_target 0 and its
    # summary says "blink #0" (EDF s5_gi4 x2, s8_gi7 x4). They now carry ids from OPP_SPAWN_BASE
    # up and print by name, so the summary tier misses and the (land, casts) tier returns every
    # blink of the same outlet with the same shape. The recorded apply always hit the FIRST spawn
    # (ApplyBlink resolved id 0 to the first creature carrying it), so the faithful current plan
    # is the one whose blink targets the LOWEST spawn id; ids are assigned in creation order, which
    # is battlefield order. References are never rewritten; this is the tool carrying the intent.
    legacy = any(a.get("verb") == "blink"
                 and (a.get("blink_target", 0) == 0 or a.get("blink_target_name") == "#0")
                 for a in (recorded.get("actions") or []))
    if legacy and hits:
        def spawn_target(pl):
            ts = [a.get("blink_target") for a in (pl.get("actions") or [])
                  if a.get("verb") == "blink" and (a.get("blink_target") or 0) >= OPP_SPAWN_BASE]
            return min(ts) if ts else None
        spawned = [(spawn_target(plans[i]), i) for i in hits if spawn_target(plans[i]) is not None]
        if spawned:
            hits = [min(spawned)[1]]
    # COMBO-OFF CONTENT ANCHOR, WIDENED (2026-09-16, EDF s3_gi2 / s14_gi13 and ten more): the
    # engine's verified finisher is now ONE standalone plan whose casts read ["Combo Off"] (the
    # mechanical COMBO OFF route), so a macro recorded as "blink Peregrine Drake x60 -- COMBO OFF"
    # (casts ["Eldrazi Displacer"]) matches it by neither summary nor (land, casts) key. The
    # (land, casts) fallback then matched the frame's SINGLE blinks, hits[0] executed "blink #0",
    # the go-off mana was floated away, and twelve of fourteen references drifted (631 -> 677
    # frames, each drifted pass adding a board the human never faced). A recorded combo_off pick
    # is the intent "execute the verified finish"; the frame's combo_off plan(s) ARE that, whatever
    # they are called today -- so anchor to them over the WHOLE menu, not only inside `hits`.
    if recorded.get("combo_off"):
        co_all = [i for i, p in enumerate(plans) if p.get("combo_off")]
        if co_all:
            want_t = next((a.get("blink_target_name") for a in (recorded.get("actions") or [])
                           if a.get("blink_target_name")), None)
            same_t = [i for i in co_all if want_t and any(
                a.get("blink_target_name") == want_t for a in (plans[i].get("actions") or []))]
            hits = same_t or co_all
    if not hits:
        return None
    # COMBO-OFF CONTENT ANCHOR (USER ruling 2026-09-09, EDF s1_gi0: "T3 is still correct... repair
    # the TOOL"). A `combo_off` plan is the engine's VERIFIED this-turn finisher; its repetition
    # count (the "x4" in summary and actions) is computed by the verifier from the current board,
    # not chosen by the human -- a payment-order change legitimately moves it (the recorded x4
    # became x8) while the recorded INTENT, "execute the verified finish on this target", is
    # unchanged. So a recorded combo_off pick anchors to the frame's combo_off plan(s), count
    # ignored (target name preferred below via action narrowing where it can). Without this tier
    # the recorded finisher's summary matches nothing, the (land, casts) key matches EVERY
    # activation of the same permanent, and hits[0] executed "blink Cloud of Faeries" instead of
    # the win -- the T3->T5 play-drift this exists to repair.
    #
    # DELIBERATELY ASYMMETRIC: a recorded pick WITHOUT combo_off is NOT steered away from a
    # current combo_off plan. `combo_off` absent means "not recorded as a finisher", which covers
    # every pre-combo_off-era recording of a manual go-off -- EDF s2_gi1's "blink Peregrine Drake
    # x23"/"x50" ARE that game's win-now blinks, and the symmetric filter (tried 2026-09-09)
    # regressed it T4->T7 by refusing to re-anchor them onto today's verified finisher. Measured,
    # not hypothetical: the filter prevented no real failure and caused that one.
    if recorded.get("combo_off"):
        co = [i for i in hits if plans[i].get("combo_off")]
        if co:
            want_t = next((a.get("blink_target_name") for a in (recorded.get("actions") or [])
                           if a.get("blink_target_name")), None)
            same_t = [i for i in co if want_t and any(
                a.get("blink_target_name") == want_t for a in (plans[i].get("actions") or []))]
            hits = same_t or co
    # ACTION-PAYLOAD NARROWING (USER 2026-09-05, Melira s1_gi0): identical-summary hits can be
    # DIFFERENT plans -- the summary hides X, the tutor target and the pod victim, so eleven
    # "Chord of Calling + pod (pay 2 life)" twins matched and hits[0] realised a Chord that
    # fetched the wrong creature, stranding the pod half and killing the replay. The reference
    # records the chosen plan's full `actions` payload; when several hits share the summary,
    # narrow to the ones whose payload matches. Falls through unchanged when nothing narrows
    # (an older emission with fewer fields, or a genuinely payload-identical set).
    if len(hits) > 1:
        want_acts = actions_key(recorded)
        narrowed = [i for i in hits if actions_key(plans[i]) == want_acts]
        if narrowed:
            hits = narrowed
    # PER-COPY narrowing (src_num, added 2026-09-08): which COPY a board activation used. Two plans
    # that activate different copies of the same card are otherwise byte-identical in every recorded
    # field, so an index resolved against a widened enumeration can silently pick the other copy and
    # re-route the turn's payment (references/Snow/claude_s4_gi3.json).
    #
    # PRESENCE-GATED, and that is load-bearing: folding src_num into action_sig instead REGRESSED
    # Melira_Pod/claude_s3_gi2 from `repaired` to a false board-diverged, because a reference saved
    # before the field exists has no src_num while the current emission does -- so the narrowing
    # matched only the plans with NO board activation, i.e. exactly the wrong subset. A new field
    # must never invalidate an old recording; it may only refine one that carries it.
    # CONVOKE COUNT (aaf229673, 2026-12-15). A noncreature cast-time convoke spell's arms (Sprout Swarm: 0 or
    # 1 Saproling tapped for its {G}) differ only in the action's `convoke` {pip, other} -- not in
    # action_sig -- and their SUMMARY changed with that commit ("(convoke: choose exact creature at cast)"
    # became the named bodies), so a recording from before it falls to the (land, casts) tier with every arm
    # in `hits`. The recorded action states the count it paid; keep the arm that pays the same. Absent
    # `convoke` = no body tapped, in every era. Inert unless the hits actually differ in convoke count.
    if len(hits) > 1:
        def _conv(pl):
            return tuple(sorted((str(a.get("card")), int((a.get("convoke") or {}).get("pip", 0) or 0),
                                 int((a.get("convoke") or {}).get("other", 0) or 0))
                                for a in (pl.get("actions") or [])))
        if len({_conv(plans[i]) for i in hits}) > 1:
            n_cv = [i for i in hits if _conv(plans[i]) == _conv(recorded)]
            if n_cv:
                hits = n_cv
    if len(hits) > 1:
        rec_acts = recorded.get("actions") or []
        if any("src_num" in a for a in rec_acts):
            want_src = sorted(a.get("src_num", 0) for a in rec_acts)
            n2 = [i for i in hits
                  if sorted(a.get("src_num", 0) for a in (plans[i].get("actions") or [])) == want_src]
            if n2:
                hits = n2
    if prefer is not None:
        want = [i for i in hits if prefer(plans[i])]
        if want:
            hits = want
            if recorded_index in want:
                return recorded_index
            return want[0]
    if recorded_index is not None and recorded_index in hits:
        return recorded_index
    return hits[0]


# A target label's VOLATILE tail: the printed power/toughness and the "(yours)" marker, which
# restate board facts rather than naming the target. "Goblin Guide (2/2, yours)" and "Goblin Guide
# (yours)" are the same creature; a pump between recordings must not make them different targets.
# "(face)" / "(self)" are NOT stripped -- those distinguish real targets ("You (face)" is a player).
# The trailing " -- ..." branch: advisory annotations appended inside the volatile parenthetical
# (the copy chooser's "(yours -- copy would immediately die to the legend rule!)", 2026-09-04).
# Warnings are display, not identity -- the recorded intent is the card name + side, so a label
# gaining an advisory must keep matching its warning-less recording (2 false enum-gaps otherwise).
# Stripped REPEATEDLY, not once: the volatile tail can be one combined group "(4/4, yours)" or
# separate groups "(4/4) (yours)". 58b3a7e8 (2026-10-01) unified the protocol's P/T label sites on
# ProtocolPTLabel, which moved the Soulfire target chooser from the first form to the second; a
# single strip left "(4/4)" behind and reported Hinata s1_gi0 as an ENUM-GAP while the recorded
# five-target option was still offered verbatim.
_LABEL_VOLATILE = re.compile(r"\s*\((?:\d+/\d+)?(?:,\s*)?(?:yours)?(?:\s*--[^)]*)?\)$")


def _strip_label_volatile(part):
    prev = None
    while prev != part:
        prev, part = part, _LABEL_VOLATILE.sub("", part)
    return part


def option_key(o):
    """STABLE content identity of an auxiliary-decision option, or None when the option has no
    order-independent identity. Three shapes are stable across engine evolution:
      * library placements (scry / reorder / surveil): what goes on top, what goes away, shuffle --
        pure card names, deterministic;
      * card picks (discard): the card name;
      * TARGET SETS: the option's `label`, normalised -- "Zada, Hedron Grinder (yours)",
        "Opponent (face) + 1/1 Spirit Token". This one used to be excluded ("no stable content
        key") and replayed by verbatim INDEX, on the reasoning that its `targets` array embeds
        battlefield indexes that legitimately shift. True of `targets`; NOT true of the label,
        which names the creatures. Index-replay means any change to the legal-target LIST silently
        re-points every recorded pick: fixing CollectOwnCreatureTargets to stop dropping tokens
        added one option to Mirrorwing's boards and drifted 8 references to a target the human
        never chose. The label is the recorded intent; positions are not.
    """
    if not isinstance(o, dict):
        return None
    if "top" in o or "away" in o or "shuffle" in o:
        return ("placement", tuple(o.get("top") or []), tuple(o.get("away") or []),
                bool(o.get("shuffle")))
    if "name" in o:
        # A permanent pick (sacrifice / bounce) carries its TAPPED state, and that is intent, not
        # position: sacrificing the Mountain that already paid is not sacrificing a fresh one
        # (burn s21_gi20: Shard Volley + Skullcrack on three Mountains needs the TAPPED one
        # sacrificed; name alone resolved to an untapped copy and stranded Skullcrack's mana).
        if isinstance(o.get("tapped"), bool):
            return ("name", o.get("name"), o["tapped"])
        return ("name", o.get("name"))
    if isinstance(o.get("label"), str) and o["label"]:
        parts = [p.strip() for p in o["label"].split(" + ")]
        return ("label", tuple(_strip_label_volatile(p) for p in parts))
    return None


def find_option(recorded, options, recorded_index=None, source=None):
    """Index of the recorded option in the CURRENT options list, matched by stable CONTENT -- the
    enumeration order of scry/reorder/discard options is not part of the contract, so a verbatim
    index silently performs a different placement when the order changes. Prefers the recorded
    index among equal matches (duplicate contents, e.g. two identical discard names). Returns the
    verbatim index when the option shape has no stable key (see option_key)."""
    if recorded is None:
        return None
    want = option_key(recorded)
    if want is None:
        return recorded_index if (recorded_index is not None
                                  and 0 <= recorded_index < len(options)) else None
    hits = [i for i, o in enumerate(options) if option_key(o) == want]
    if not hits and source == "Searing Blaze" and want[0] == "label":
        # The old one-step creature dialog named an opposing token without a side suffix;
        # the new second stage says "(opponent)" after the player was chosen separately.
        hits = [i for i, o in enumerate(options)
                if (key := option_key(o)) and key[0] == "label"
                and tuple(part.removesuffix(" (opponent)") for part in key[1]) == want[1]]
    if not hits and want[0] == "name" and len(want) == 3:
        # The recorded tapped state is not reproducible (the payment moved): same card, any state.
        hits = [i for i, o in enumerate(options) if (option_key(o) or ())[:2] == want[:2]]
    if not hits:
        return None
    if recorded_index is not None and recorded_index in hits:
        return recorded_index
    return hits[0]


def engine_flags(d):
    """The AI's own answer to a FLAGS frame as its full 0/1 vector, or None for any other frame. Two
    shapes read one 0/1 flag per entry, not an index, and re-emit the frame until all are in:
      * put-any-subset (dragon / sac_tutor / revive / rummage: max_puts + candidates + ai_set), whose
        default is the ai_set candidates -- a lone 0 there means "put nothing";
      * Soulfire Eruption's `target` frame (random_damage), one flag per legal_targets entry, whose
        default is options[heuristic_default]'s set -- sending heuristic_default itself as each flag
        targets EVERYTHING, your own creatures included."""
    if (isinstance(d.get("max_puts"), int) and isinstance(d.get("candidates"), list)
            and isinstance(d.get("ai_set"), list)):
        on = set(d["ai_set"])
        return [1 if i in on else 0 for i in range(len(d["candidates"]))]
    if d.get("type") == "target" and d.get("random_damage") and isinstance(d.get("legal_targets"), list):
        opts, hd = d.get("options") or [], d.get("heuristic_default")
        if isinstance(hd, int) and 0 <= hd < len(opts):
            want = {(t.get("kind"), t.get("index")) for t in opts[hd].get("targets") or []}
            return [int((t.get("kind"), t.get("index")) in want) for t in d["legal_targets"]]
        return [1] + [0] * (len(d["legal_targets"]) - 1)
    return None


def engine_default(d, nth=0):
    """The answer the engine itself would give for a frame the reference never recorded.
    Every emitted frame carries `heuristic_default` (= the AI's pick); the mulligan/bottom
    frames carry `ai_choice` instead. Answering from these makes a NEWLY ADDED decision point
    non-destructive: the replay proceeds exactly as the unattended engine would, and the
    reference's own recorded picks stay aligned to the decisions it actually recorded.
    A flags frame (engine_flags) is answered one flag at a time: `nth` = how many of its flags were
    already sent (the caller counts its re-emissions)."""
    fl = engine_flags(d)
    if fl is not None:
        return (fl[nth] if 0 <= nth < len(fl) else 0), "ai_flags"
    ac = d.get("ai_choice")
    if isinstance(ac, int):
        return ac, "ai_choice"
    if isinstance(ac, dict) and isinstance(ac.get("index"), int):
        return ac["index"], "ai_choice"
    hd = d.get("heuristic_default")
    if isinstance(hd, int):
        return hd, "heuristic_default"
    return 0, "fallback"


def _max_rep_for(plans, card_name):
    """The largest replicate count any current plan offers for `card_name`.

    This is the stand-in for the OLD engine's default, which was greedy-max: replicate as many times
    as the mana left after the cast allowed. It is an upper bound rather than that exact number (the
    new pricing can reserve a copy the old payment stranded -- which is the whole point of the fix),
    so a reference whose count is not recoverable this way falls through to the plain content match
    and is reported honestly as drift rather than silently re-answered."""
    best = -1
    for pl in plans:
        for a in (pl.get("actions") or []):
            if a.get("card") == card_name and "replicate_count" in a:
                best = max(best, a["replicate_count"])
    return best


def replicate_intent(dec, kept, ri):
    """What the reference's own line replicated on this turn: {source card name: count}.

    Replicate (CR 702.56) used to be asked at the Sliver's RESOLUTION -- after the plan was
    committed and the mana already spent -- so a reference records it as its own `replicate` frame
    with a `source` and a `chosen` count. It is now a plan VARIANT (Action::replicate_count), priced
    into the cast, which is what lets the whole-turn payment reserve the copies' coloured pips
    instead of stranding them. Two consequences for a reference saved under the old protocol:

      * its main_phase frame now matches SEVERAL current plans that differ only in the count, and
      * its `replicate` frame no longer occurs at all.

    Both are repaired from this map: the count picks the variant (find_plan's `prefer`), and having
    consumed the intent, the vanished frame is losslessly skippable. The lookup is forward-only and
    turn-scoped because that is where the old dialog fired -- at resolution of a cast the SAME turn's
    main_phase frame committed.

    Absence of a frame is NOT "replicate zero": references predating the chooser have no frames at
    all, and for those the old engine's own default -- greedy max -- is the recorded intent. The
    caller distinguishes the two cases; this returns only what the reference actually says.
    """
    turn = _tkey(dec)
    out = {}
    for rec in kept[ri:]:
        rd = rec.get("decision") or {}
        if rd.get("type") != "replicate":
            continue
        if _tkey(rd) != turn:
            break                      # a later turn: this turn's dialogs are all behind us
        chosen = rec.get("chosen")
        if isinstance(chosen, int) and rd.get("source"):
            out[rd["source"]] = chosen
    return out


def free_cast_intent(dec, kept, ri):
    """Answer an unaligned `free_cast` frame from the RECORDED INTENT, not from a blind default.

    Maelstrom Archangel's "you may cast a spell without paying its mana cost" used to be spent as a
    `#FREE` variant folded into the main-phase plan list, so a reference saved then recorded the free
    cast as an ordinary `cast: <card>` pick -- indistinguishable from a paid cast (the `(free)` marker
    did not exist yet). Moving it to its own one-time decision inserts a frame those references
    predate, and NO fixed default is right for all of them: seed 6 passed (declining is faithful)
    while seeds 4 and 7 free-cast Unite the Coalition to win a turn earlier (declining costs them
    that turn). So read the reference's own line for the phase this trigger fires in -- the
    post-combat main of the same turn -- and cast whatever it cast, else decline.

    Returns (pick, source) or None when the reference has nothing to say (caller falls back).
    """
    turn = _tkey(dec)
    cands = dec.get("candidates") or []
    if not cands:
        return None
    by_name = {c.get("name"): c.get("index") for c in cands}
    for rec in kept[ri:]:
        rd = rec.get("decision") or {}
        if rd.get("type") != "main_phase" or _tkey(rd) != turn:
            continue
        if rd.get("phase") != "post_main":
            continue
        chosen = rec.get("chosen")
        if not isinstance(chosen, int) or chosen < 0:
            return -1, "recorded-intent(pass)"        # the reference declined this phase
        plan = next((p for p in (rd.get("plans") or []) if p.get("index") == chosen), None)
        if not plan:
            return None
        for nm in (plan.get("casts") or []):
            if nm in by_name:
                return by_name[nm], f"recorded-intent({nm})"
        return -1, "recorded-intent(no free cast)"
    return None


def target_intent(dec, kept, ri):
    """Answer an unaligned `target` frame from the RECORDED INTENT, not from a blind default.

    A solo-target trick's target used to be a PLAN variant ("cast: Scale the Heights → Goblin
    Instigator"), so references saved then recorded it inside the chosen plan's action
    (`enchant_target_name`) and carry no `target` frame at all. It is now asked at RESOLUTION off
    the board -- the plan no longer fans one variant per target -- so those references hit a frame
    they predate, and the engine default aims somewhere else (Mirrorwing s3_gi2: the reference
    pumped Goblin Instigator, the default picks another 1/1 and the win slips a turn). The
    reference does record what it wanted; read it. Same shape as free_cast_intent.

    Returns (pick, source) or None when the reference says nothing (caller falls back).
    """
    src, turn = dec.get("source"), _tkey(dec)
    if not src:
        return None
    for rec in reversed(kept[:ri]):                 # the plan this cast came from, most recent first
        rd = rec.get("decision") or {}
        if rd.get("type") != "main_phase" or _tkey(rd) != turn:
            continue
        chosen = rec.get("chosen")
        if not isinstance(chosen, int) or chosen < 0:
            continue
        plan = next((p for p in (rd.get("plans") or []) if p.get("index") == chosen), None)
        if not plan:
            continue
        want = next((a.get("enchant_target_name") for a in (plan.get("actions") or [])
                     if a.get("card") == src and a.get("enchant_target_name")), None)
        if not want:
            continue
        for o in (dec.get("options") or []):
            if (o.get("label") or "").startswith(want):
                return o.get("index"), f"recorded-intent({want})"
        return None
    return None


def sacrifice_intent(dec, kept, ri):
    """Answer an unaligned `sacrifice` frame from the RECORDED BOARD, not from a blind default.

    A sacrifice-as-cost (Natural Order) used to be the engine's own pick, so references saved then
    carry no `sacrifice` frame. The engine default has since changed, and answering from it put a
    different elf in the graveyard: StompySurprise v1 s12_gi11 T3 recorded Arbor Elf sacrificed, the
    default (option 0) is Elvish Mystic. The win turn happened to survive, so the drift gate passed
    while every later board (and the review's hand-off rungs) sat on a game the user never played.
    The next recorded frame of the SAME turn shows which permanent left: pick the option whose name
    the recorded board has fewer of. Ambiguous or no later frame this turn -> None (caller falls back).
    """
    if ri >= len(kept):
        return None
    nxt = kept[ri].get("decision") or {}
    if nxt.get("turn") != dec.get("turn"):
        return None
    now = collections.Counter(p.get("name") for p in (dec.get("me") or {}).get("battlefield") or [])
    after = collections.Counter(p.get("name") for p in (nxt.get("me") or {}).get("battlefield") or [])
    gone = {o.get("name") for o in (dec.get("options") or []) if now[o.get("name")] > after[o.get("name")]}
    if len(gone) != 1:
        return None
    want = gone.pop()
    pick = next(o.get("index") for o in dec["options"] if o.get("name") == want)
    return pick, f"recorded-board({want})"


# Verdicts a fallback repair may replace: the recorded line did NOT reproduce. ok/repaired/beaten are kept as they
# are (a repair never touches a reference that replays today), and so is a contract failure (a harness defect).
_FALLBACK_FAILED = ("play", "shuffle-dead", "board-diverged", "unresolvable")
# The detail prefix of a reference that reproduced only under the legacy Orchard taps; main() tallies it.
ORCHARD_REPAIR_TAG = "repaired (legacy Orchard taps)"


def _needs_orchard_fallback(path):
    """An UNSTAMPED reference that names Forbidden Orchard anywhere (its deck, its board, its log): the only kind
    --legacy-orchard-turn-tap can change. Cheap text test, so no other reference ever pays for a second walk."""
    try:
        with open(path) as f:
            raw = f.read()
        return "Forbidden Orchard" in raw and not json.loads(raw).get("orchard_tap_trigger")
    except (OSError, ValueError):
        return False


def check_reference(path, collect=None, metadata=None):
    """_check_reference_walk (the plain replay), then the FALLBACK REPAIR for a reference recorded before Forbidden
    Orchard's tap-trigger correction (see recording_rule_args, `orchard_tap_trigger`).

    The fallback replays the reference again with each Orchard TAPPED -- legally -- at the start of main 1 and as it
    enters, which is the Spirit count the pre-correction engine credited for free. It runs ONLY when the plain
    replay failed to reproduce the recorded line, and its verdict is taken ONLY when it reproduces the recorded line
    AND outcome (ok / repaired; never `beaten`, which would be a different win turn). Otherwise the plain verdict
    stands, with a note that the fallback was tried. So it cannot break a reference that replays today, and it is
    never silent: the detail starts with ORCHARD_REPAIR_TAG and main() prints a tally of them.
    """
    c1 = {} if collect is not None else None
    ok, kind, detail = _check_reference_walk(path, c1, orchard_tap=False, metadata=metadata)
    if not (ok and kind in _FALLBACK_FAILED and _needs_orchard_fallback(path)):
        if collect is not None and c1:
            collect.clear(); collect.update(c1)
        return ok, kind, detail
    c2 = {} if collect is not None else None
    ok2, kind2, detail2 = _check_reference_walk(path, c2, orchard_tap=True, metadata=metadata)
    if ok2 and kind2 in _FALLBACK_FAILED and kind2 != "unresolvable":
        # _check_reference_walk pins the recorded line by name only after an enum-gap, because on the plain path a
        # board difference means the game diverged upstream. Under the taps the board DOES differ by construction
        # (each Orchard is tapped where the recording shows it untapped, and its unit floats), and the extra float
        # can widen a frame past the plan-space valve: Hinata/claude_s4_gi3 T6 goes 200 -> 12,719 plans and the
        # recorded Reality Spasm + Irencrag Feat + Crackle line is dropped, yet enumerated once named. So the
        # fallback's own walk gets the pin for every failing class. Still accepted only if line and outcome match.
        c3 = {} if collect is not None else None
        ok3, kind3, detail3 = walk_reference(path, collect=c3, valve=VALVE_POSITIONS, pin_lines=True,
                                             orchard_tap=True, metadata=metadata)
        if ok3 and kind3 in ("ok", "repaired"):
            detail2 = (f"{detail3}; the recorded line was PINNED by name (the unpinned tapped walk: {kind2}: "
                       f"{detail2[:200]})")
            ok2, kind2, c2 = ok3, kind3, c3
    if ok2 and kind2 in ("ok", "repaired"):
        if collect is not None and c2:
            collect.clear(); collect.update(c2)
        return ok2, "repaired", (f"{ORCHARD_REPAIR_TAG}: the plain replay failed ({kind}: {detail[:200]}); with "
                                 f"each Orchard tapped at main-1 start / on entry the recorded line and outcome "
                                 f"reproduce; {detail2}")
    if collect is not None and c1:
        collect.clear(); collect.update(c1)
    return ok, kind, (f"{detail} (legacy Orchard-tap fallback also failed: "
                      f"{kind2 if ok2 else 'contract'}: {detail2[:300]})")


def _check_reference_walk(path, collect=None, orchard_tap=False, metadata=None):
    """walk_reference at the replay plan-space bound, with ONE retry that additionally PINS the
    recorded line by name if the first attempt died inside the engine rather than reaching a
    verdict.

    TWO LAYERS, because they answer two different failures and the cheap one answers almost
    everything. The bound (VALVE_POSITIONS) is what keeps a wide frame's plan list inside this
    harness's memory, and it applies to every reference. The PIN prioritizes a specific
    recorded line's groups -- it does not exempt them from the bound -- so it is held back for
    a reference the bound alone cannot replay. Keeping it off the common path is not timidity:
    `--full-enum` is not a neutral pin (it re-enumerates the frame a second time and emits a
    `search_gap` event asserting the search failed to offer the line), so applying it to all 442
    references would double the sweep's enumeration work and write a false search-failure event
    into every frame of it. The clean version is a neutral replay-only pin channel in the engine --
    see docs/design/reference-repair-2026-10-03.md.

    THE RETRY ALSO FIRES ON ENUM-GAP, and that is what makes the bound above safe to apply at all.
    A tighter bound means the valve drops MORE groups, so it can take a recorded line out of the
    menu -- which the walk would report as "a previously-offered plan is no longer enumerated", the
    loud class. A successful pin establishes bound loss, but a failed pin is inconclusive:
    its requested groups can themselves exceed the budget. The CLI retries truncated failures
    serially at the actual viewer bound before attributing them to an engine change.

    USER 2026-10-03: *"there should not be failing references. We should repair them."*
    """
    RETRYABLE = ("engine",        # the engine fell over (bad_alloc on a wide frame)
                 "unresolvable")  # enum-gap: possibly only the valve's doing -- see above
    ok, kind, detail = walk_reference(path, collect=collect, valve=VALVE_POSITIONS,
                                       orchard_tap=orchard_tap, metadata=metadata)
    if ok and kind != "unresolvable":
        return ok, kind, detail
    if kind not in RETRYABLE:
        return ok, kind, detail
    c2 = {} if collect is not None else None
    ok2, kind2, detail2 = walk_reference(path, collect=c2, valve=VALVE_POSITIONS, pin_lines=True,
                                         orchard_tap=orchard_tap, metadata=metadata)
    if not ok2 or kind2 == "unresolvable":
        # Still failing: report the FIRST verdict, which describes the reference as it is actually
        # configured, and say the fallback was tried so the next reader does not repeat it.
        # A name pin can itself lose a group when its variants/orders exceed the cap.
        # It therefore cannot prove the recorded line is absent from the enumerator.
        return ok, kind, (f"{detail} (also absent with the recorded line PINNED by name "
                          f"at the {VALVE_POSITIONS}-position replay bound; a name pin does not "
                          f"prove the bound retained every required group)" if kind == "unresolvable"
                          else f"{detail} (retry with the recorded line pinned by name also failed)")
    if collect is not None and c2:
        collect.clear(); collect.update(c2)
    return ok2, kind2, (f"{detail2}; recovered by PINNING the recorded line by name -- the "
                        f"plan-space valve had dropped it, the enumerator still offers it")


def walk_reference(path, collect=None, valve=None, pin_lines=False, orchard_tap=False, metadata=None):
    """See _walk_reference. Owns the walk's interactive replay child (closed on every exit)."""
    sess = _ReplaySession()
    try:
        return _walk_reference(path, collect, valve, pin_lines, sess, orchard_tap, metadata)
    finally:
        sess.close()


def _walk_reference(path, collect, valve, pin_lines, sess, orchard_tap=False, metadata=None):
    """Replay one reference by INTENT, validating the contract at every step.

    collect: optional dict; on return it holds the replay ingredients ('deck', 'prof', 'seed',
    'gi', 'force', 'side', 'mt', 'resolved' = the content-resolved pick stream actually sent).
    scripts/ref_regenerate.py uses this to re-write a repaired reference as a fresh engine trace.

    A reference records each pick as a positional index into that step's plan list, but it also
    records the full description of the plan it chose (summary/land/casts). Indices are fragile --
    they silently re-point whenever the plan set changes or a new decision point is inserted
    upstream -- so this walk aligns on decision IDENTITY and resolves each pick by CONTENT:

      * a frame the reference recorded  -> replay its recorded pick, re-resolved to whatever index
        now carries the same plan summary (an index shift is repaired, not reported as drift),
      * a frame the reference does NOT have (a decision point added after it was saved) -> answer
        from the engine's own heuristic_default/ai_choice and consume NO recorded pick, so the rest
        of the recorded line stays aligned,
      * a frame the reference HAS that the engine no longer emits (a decision point removed after
        it was saved) -> skip it, provided the human declined it, so the rest of the recorded line
        stays aligned. Insertion and deletion are the same problem from opposite ends; handling
        only one of them strands every pick after the first removed frame.

    Returns (contract_ok, kind, detail) where kind is one of:
      "ok"            -- contract holds AND the recorded outcome reproduces,
      "repaired"      -- outcome reproduces, but only after repairing stale indices / answering
                         decision points the reference predates. NOT a regression: the played line
                         is intact. Re-save the reference to make the repairs permanent.
      "play"          -- the line replays to a terminal with a DIFFERENT outcome: a real behaviour
                         change to review,
      "shuffle-dead"  -- a recorded plan is gone AND the hand at that frame differs from the
                         recorded one: a mid-game reshuffle (fetch crack, cantrip shuffle) moved
                         the draws, so the line targets cards that are no longer there. The
                         ACCEPTED drift class -- only re-playing the game by hand restores it,
      "unresolvable"  -- a recorded plan is gone while the hand is IDENTICAL: the engine stopped
                         offering a plan it used to offer for the same state. An enumeration gap
                         worth investigating -- this is the loud category,
      "mulligan"      -- the engine opens a genuinely DIFFERENT hand (compared like-for-like against
                         the same decision frame), so the recorded game no longer occurs.
    """
    ref = json.load(open(path))
    # The dir RELATIVE TO references/, not just its last segment: a versioned reference lives at
    # references/<Deck>/<version>/, where the last segment is the version slug and resolves to no
    # deck at all. basename() silently turned every such reference into an "unknown deck dir".
    deck_dir = os.path.dirname(os.path.relpath(path, "references"))
    # references/suboptimal/<Deck>[/<version>]/ mirrors the deck layout one level down, so the deck
    # is the path BELOW `suboptimal/` (USER 2026-10-22: suboptimal games are replayed too).
    if deck_dir.startswith("suboptimal/"):
        deck_dir = deck_dir[len("suboptimal/"):]
    if deck_dir not in DECKS:
        # LOUD, not `ok`. This used to return ok/"skip", so a reference dir missing from DECKS was
        # counted as verified while never being replayed at all -- 30 Goblins + 10 Creature Giving
        # references sat in that blind spot, including the deck a 13-issue viewer batch was built
        # against. A reference we cannot resolve a deck for is UNVERIFIED, and must say so.
        _stem = deck_dir.split("/")[0]
        return False, "play", (f"unknown deck dir {deck_dir!r} -- NOT replayed; expected "
                               f"decks/{deck_dir}/{_stem}.cod|.txt + .profile.json "
                               "(the per-deck folder layout this map is DERIVED from; for a "
                               "VERSIONED reference dir <Deck>/v<N>-<slug> the decklist is named "
                               "for the DECK and only the folder carries the version), "
                               "else add a row to _DECK_OVERRIDES "
                               f"in this file (note references/<dir> need not match decks/<dir>)")
    deck, prof = DECKS[deck_dir]
    seed, gi = ref["seed"], ref["game_index"]
    # --firebreathe / --storage-hold / --cast-order the ref used (+ the recorded lines pinned by
    # name on the retry path; see side_channel_args).
    side = side_channel_args(ref["decisions"], pin_lines=pin_lines) + recording_rule_args(ref, orchard_tap)
    ordmap = OrdinalMap()
    force = force_arg(ref)   # reconstruct the recorded opening hand when the reference carries it
    # The reference's own decisions, in the order the positional stream used to address them. Under
    # --force-mulligan the engine resolves keep/bottom internally, so those carry no answer here.
    kept = [d for d in ref.get("decisions", [])
            if d["decision"].get("type") not in SIDE_CHANNEL_TYPES
            and not (force is not None and d["decision"].get("type") in FORCED_MULLIGAN_TYPES)]
    # A reference that won later than the default horizon (Hinata s12_gi11 wins T9) needs a
    # horizon that covers it, else the replay can never reach its recorded terminal.
    mt = max(8, ref.get("win_turn") or 0)

    resolved = []        # the pick stream actually sent (content-resolved + defaults filled in)
    flag_sent = {}       # (frame ident, decision_index) -> flags already sent to an unrecorded flags frame
    # Aligned MAIN-PHASE frames, in walk order: where each one sits in `resolved`. This is the
    # alignment that viewer_validate_check.js needs and used to approximate on its own -- it lets
    # that check replay the exact prefix that lands the engine on a given recorded frame, instead
    # of assuming the recording's positional indices still line up. Sharing this walk is the point:
    # two independent alignment implementations is how the validate check silently drifted to 141
    # stale failures (docs/design/viewer-validate-stream-alignment.md).
    frames = []
    if collect is not None:
        collect.update(deck=deck, prof=prof, seed=seed, gi=gi, force=force, side=side, mt=mt,
                       valve=valve,         # the plan-space bound `resolved`'s indices address
                       resolved=resolved,   # 'resolved' is THIS list; it fills in as the walk runs
                       frames=frames)
    ri = 0               # how many of the reference's own decisions have been consumed
    inserted, shifted, vanished, skipped, reordered = [], [], [], [], []
    # (turn, source, count) triples this walk actually pinned into a committed plan. Lets the
    # deletion skip tell "the dialog moved into the plan and its answer was applied" apart from
    # "the dialog vanished and the answer was lost" -- only the first is a lossless repair.
    honoured = set()
    # Free casts an inserted (ref-predating) frame already made from RECORDED INTENT, keyed by
    # turn (FiveColour s1_gi0, 2026-09-05): Maelstrom Archangel's charge moved from a post-main
    # #FREE plan variant to its own combat-time frame, so free_cast_intent reads the DONOR
    # post-main pick and casts it early -- but that donor pick still sits in `kept`. When the
    # walk reaches it the card is on the battlefield, its plan is legitimately gone, and the
    # hand-differs classifier mis-blamed a reshuffle. This map lets the donor frame be
    # recognised as satisfied-early and passed instead.
    freecast_done = {}
    hand_checked = False
    first_board_div = None   # see the tracker below: the CAUSE frame, not the symptom frame
    # Recorded convoke-body picks whose frames the engine no longer emits (see _declined): (frame, the
    # permanent number the human tapped). Verified on the next aligned board, then cleared.
    convoke_expect = []

    def stale_pass_frame(entry, dec):
        """§2a compat (TREASURE_PAY_COMPAT): is this recorded frame a PASS on a main-phase decision
        that sits strictly BEFORE the engine's current frame -- i.e. a fan-era re-prompt that can
        no longer occur (no crack action left to offer), safe to skip because passing it changed
        nothing? A stale frame with a REAL recorded cast is never skipped."""
        d = entry.get("decision") or {}
        if d.get("type") != "main_phase":
            return False
        rec = entry.get("chosen")
        rec0 = rec[0] if isinstance(rec, list) and rec else rec
        try:
            if int(rec0) != -1:
                return False
        except (TypeError, ValueError):
            return False
        rank = {"pre_main": 0, "post_main": 1}
        dt, ct = _tkey(d), _tkey(dec)
        if not isinstance(dt, int) or not isinstance(ct, int):
            return False
        if dt < ct:
            return True
        return (dt == ct and d.get("phase") in rank and dec.get("phase") in rank
                and rank[d.get("phase")] < rank[dec.get("phase")])
    # One invocation per decision; bounded well above any real game so a protocol change that
    # loops cannot hang the suite (that is why these checks live outside smoke/regression).
    for _ in range(400):
        rc, out = sess.replay(deck, prof, seed, gi, resolved, force, side, mt, valve=valve)
        if "Error:" in out or rc not in (0, 70):
            # Kind "engine" (still a contract-fail: the `False` is what the report reads) so the
            # retry in check_reference can tell "the engine fell over" apart from every other
            # contract failure. Retrying a malformed reference or an unresolvable deck dir at a
            # different plan-space bound cannot help, and a blanket retry would hide that.
            return False, "engine", f"engine error after {len(resolved)} picks (rc={rc}): {out.strip()[-160:]}"
        if rc == 0:  # clean terminal
            m = RES_RE.search(out)
            if not m:
                return False, "play", f"exit 0 but no well-formed CLAUDE_RESULT after {len(resolved)} picks"
            res = json.loads(m.group(1))
            if metadata is not None:
                metadata["terminal"] = {"won": res.get("won"), "win_turn": res.get("win_turn")}
            drift = (res.get("won") != ref.get("won")) or (res.get("win_turn") != ref.get("win_turn"))
            repairs = []
            if shifted:
                repairs.append(f"{len(shifted)} stale index/indices repaired (e.g. {shifted[0]})")
            if inserted:
                repairs.append(f"{len(inserted)} decision(s) the ref predates answered by engine "
                               f"default (e.g. {inserted[0]})")
            if vanished:
                repairs.append(f"{len(vanished)} declined decision(s) the engine no longer offers "
                               f"skipped (e.g. {vanished[0]})")
            if skipped:
                repairs.append(f"{len(skipped)} recorded pass-frame(s) collapsed by §2a skipped "
                               f"(e.g. {skipped[0]})")
            if reordered:
                repairs.append(f"{len(reordered)} sub-decision(s) answered in the plan's new cast "
                               f"order (e.g. {reordered[0]})")
            if ri < len(kept):
                repairs.append(f"terminated with {len(kept) - ri}/{len(kept)} recorded decisions unused")
            det = (f"replay won={res.get('won')} win_turn={res.get('win_turn')} "
                   f"vs ref won={ref.get('won')} win_turn={ref.get('win_turn')}")
            if repairs:
                det += "; " + "; ".join(repairs)
            if drift:
                # A SUBOPTIMAL reference is a line the user saved as beatable, and the expectation is
                # that we STRICTLY BEAT it (USER 2026-10-22). Replaying it to an EARLIER win is that
                # expectation met, not drift; a later win or a loss still gates as play-drift.
                if (_is_suboptimal(path) and res.get("won")
                        and (not ref.get("won") or res.get("win_turn") < ref.get("win_turn"))):
                    return True, "beaten", det
                return True, "play", det
            return True, ("repaired" if (shifted or inserted or vanished or skipped or reordered)
                          else "ok"), det
        # rc == 70: a decision frame -- contract checks first.
        m = DEC_RE.search(out)
        if not m:
            return False, "play", f"exit 70 but no well-formed CLAUDE_DECISION after {len(resolved)} picks"
        try:
            dec = json.loads(m.group(1))
        except json.JSONDecodeError as e:
            return False, "play", f"malformed decision JSON after {len(resolved)} picks: {e}"
        missing = REQUIRED_DECISION_KEYS - dec.keys()
        if missing:
            return False, "play", f"decision after {len(resolved)} picks missing keys {missing}"
        if dec.get("type") == "main_phase" and not isinstance(dec.get("plans"), list):
            return False, "play", f"main_phase decision after {len(resolved)} picks has no plans list"
        # Observe BEFORE alignment/defaults: a dropped activation can make the walk
        # pass this frame and drift much later. Keep this evidence across every
        # plain/pinned/Orchard attempt, separately from the chosen resolved stream.
        if metadata is not None and dec.get("plans_truncated"):
            metadata["truncated"] = True

        aligned = ri < len(kept) and frame_ident(dec) == frame_ident(kept[ri]["decision"])
        if aligned and legacy_blaze_player_stage(dec, kept[ri]["decision"]):
            aligned = False
        if (not aligned and ri < len(kept) and dec.get("type") != "main_phase"
                and kept[ri]["decision"].get("type") != "main_phase"):
            # SUB-DECISIONS OF ONE PLAN, ASKED IN A NEW ORDER (2026-10-15, burn s17 gi16). The
            # frames a committed plan raises while it executes -- each cast's target, a Shard
            # Volley's sacrifice -- come in the order the engine CASTS the plan's spells, and that
            # order is a deck's cast order, which can change after a reference is saved (burn's
            # USER order sequences Shard Volley before Skullcrack; the recording, made when the
            # sac-land burn was hoisted to the end, asked Skullcrack's target first). Strict
            # left-to-right alignment then reads Volley's target as an INSERTION, never consumes
            # the recorded one, jams `ri` on it, and every later recorded pick -- the next turn's
            # land drop included -- is answered by default: a T5 win replayed as T8 with the same
            # human line. These frames belong to ONE plan (the run of non-main frames before the
            # next recorded main_phase frame) and carry distinct identities (type, turn, source),
            # so answering the frame the engine asks NOW with the recorded answer for that same
            # identity is lossless: the human's picks are all applied, only in the engine's order.
            g = next((k for k in range(ri, len(kept))
                      if kept[k]["decision"].get("type") == "main_phase"), len(kept))
            j = next((k for k in range(ri + 1, g)
                      if frame_ident(kept[k]["decision"]) == frame_ident(dec)
                      and not legacy_blaze_player_stage(dec, kept[k]["decision"])), None)
            if j is not None:
                kept.insert(ri, kept.pop(j))
                reordered.append(f"{frame_ident(dec)}")
                aligned = True
        if not aligned and ri < len(kept):
            # DELETION, the mirror of the insertion case below. A frame the reference recorded may
            # simply STOP OCCURRING -- an engine fix can remove the only option a re-prompt existed
            # to offer, and then there is nothing to prompt for. Aligning strictly left-to-right
            # cannot express that: the walk holds `ri` on the vanished frame, mis-reads the NEXT
            # real frame as an insertion, passes it, and every later recorded pick is stranded.
            # That is not drift, it is the checker losing the thread -- and it cost a user their
            # whole T5 line (Dragonstorm s26_gi25: the two T4 re-prompts whose entire plan list was
            # the illegal `Lotus Bloom (other)` suspend of an Apex-staged card, removed with that
            # bug, made the reference read as a T5->T6 regression the engine never had).
            #
            # So skip forward to the next recorded frame with this identity -- but ONLY over frames
            # the human DECLINED. A pass carries no intent, so dropping it is a no-op; a recorded
            # frame with a real pick is user work, and silently stepping over it would fabricate a
            # line the human never played. That stays loud (falls through to the insertion branch,
            # and the stranded picks surface as drift), which is the whole point: repair what is
            # provably lossless, report what is not.
            def _declined(rec):
                if rec["decision"].get("type") == "main_phase" and rec.get("chosen") == -1:
                    return True
                # A recorded REPLICATE frame the engine no longer emits is losslessly skippable --
                # but only once its intent has actually been APPLIED. The count moved out of this
                # dialog and into the plan (Action::replicate_count), so the main_phase pick just
                # ahead of it already committed the human's k; skipping the now-dead frame drops a
                # duplicate, not a decision. `honoured` records the (turn, source, k) triples the
                # walk really did pin, so a frame whose count was NOT reproduced still stays loud.
                rd_ = rec["decision"]
                if rd_.get("type") == "replicate":
                    return (_tkey(rd_), rd_.get("source"), rec.get("chosen")) in honoured
                # Isochron Scepter's "cast the copy?" is no longer offered (USER 2026-12-13): the engine
                # always casts it (EffectHandler.cpp ResolveScepterCastCopy). A recorded CAST answer is
                # therefore exactly what now happens, so the dead frame drops nothing. A recorded
                # DECLINE is a line the engine can no longer play and stays loud.
                # Same for Pyromancer Ascension's "add a quest counter?" (USER 2026-12-13, always taken).
                if (rd_.get("type") == "free_cast" and always_taken_free_cast(rd_.get("source"))
                        and rec.get("chosen") != -1):
                    return True
                # Sprout Swarm's per-creature convoke picker ("Sprout Swarm (convoke green #1)") was
                # DELETED by aaf229673 (USER 2026-12-15: "I probably shouldn't be asked to choose
                # creatures to tap from a dialog"): the cast now taps free bodies first by itself. The
                # count it pays is on the plan (find_plan's convoke tier), so the dead frame only named
                # WHICH body -- skippable, but not on trust: the body it named is checked below
                # (convoke_expect) on the next aligned board, by permanent number, and a different body
                # tapped is reported as board-diverged rather than silently accepted.
                if rd_.get("type") == "dig" and _CONVOKE_BODY_SRC.search(str(rd_.get("source") or "")):
                    return True
                return False
            j = next((k for k in range(ri + 1, len(kept))
                      if frame_ident(kept[k]["decision"]) == frame_ident(dec)
                      and not legacy_blaze_player_stage(dec, kept[k]["decision"])), None)
            if j is not None and all(_declined(kept[k]) for k in range(ri, j)):
                for k in range(ri, j):
                    rk = kept[k]["decision"]
                    convoke_body = (rk.get("type") == "dig"
                                    and bool(_CONVOKE_BODY_SRC.search(str(rk.get("source") or ""))))
                    if convoke_body:
                        ch = kept[k].get("chosen")
                        ch = ch[0] if isinstance(ch, list) and ch else ch
                        ex = rk.get("examined") or []
                        num = (ex[ch].get("number") if isinstance(ch, int) and 0 <= ch < len(ex) else None)
                        convoke_expect.append((frame_ident(rk), num))
                    why = ("count moved into the plan" if rk.get("type") == "replicate"
                           else "now always taken" if always_taken_free_cast(rk.get("source"))
                           else "convoke body now tapped automatically" if convoke_body
                           else "declined")
                    vanished.append(f"{frame_ident(kept[k]['decision'])}({why})")
                ri = j
                aligned = True
        if not aligned and TREASURE_PAY_COMPAT:
            # §2a compat: consume recorded pass-frames the engine can no longer present (the
            # fan-era re-prompts) so the alignment pointer does not jam and default every
            # subsequent real decision. See stale_pass_frame for the (deliberately narrow) test.
            while ri < len(kept) and stale_pass_frame(kept[ri], dec):
                skipped.append(f"{frame_ident(kept[ri]['decision'])}")
                ri += 1
            aligned = (ri < len(kept) and frame_ident(dec) == frame_ident(kept[ri]["decision"])
                       and not legacy_blaze_player_stage(dec, kept[ri]["decision"]))
        if not aligned:
            # A decision this reference never recorded (a point added after it was saved, or an
            # extra frame because the line ran longer). Consume no recorded pick. For a MAIN_PHASE
            # frame the faithful answer is PASS: the reference's own decisions already express
            # everything the human cast that turn, so an extra re-prompt (added by later engine
            # work) must add nothing -- answering it with a plan would cast cards the recorded
            # line needs later. For every other type, answer as the unattended engine would.
            if dec.get("type") == "main_phase":
                pick, src = -1, "pass"
            elif dec.get("type") == "free_cast":
                # A "may" trigger the reference predates. The intent scan applies ONLY to
                # Maelstrom Archangel's from-hand charge, whose old protocol recorded the free
                # cast inside the post-main plan (see free_cast_intent) -- for it, fall back to
                # the engine default (decline) when the reference says nothing. A TRIGGER-
                # RESOLUTION free cast (cascade / Breaching Dragonstorm / Creative Technique)
                # never rode any plan: the pre-decision engine auto-took it inline, so the
                # faithful answer is the frame's own heuristic_default (= the AI take, per the
                # emitter's source-keyed predates-default). Scanning the post-main plan for
                # those declined cascade casts the recorded game had actually made and replayed
                # a won treasure_hunt reference into a loss (claude_s8_gi7, 2026-09-03).
                if dec.get("source") == "Maelstrom Archangel":
                    intent = free_cast_intent(dec, kept, ri)
                    pick, src = intent if intent else engine_default(dec)
                    if intent and isinstance(pick, int) and pick >= 0:
                        nm = next((c.get("name") for c in (dec.get("candidates") or [])
                                   if c.get("index") == pick), None)
                        if nm:
                            freecast_done.setdefault(_tkey(dec), []).append(nm)
                else:
                    pick, src = engine_default(dec)
            elif dec.get("type") == "target":
                # A trick target that used to ride the PLAN and is now asked at resolution: aim it
                # where the reference's own plan aimed it (see target_intent).
                if ri < len(kept) and legacy_blaze_player_stage(dec, kept[ri]["decision"]):
                    # The recorded creature fixes the player for the new first stage.
                    old = kept[ri]
                    chosen = old.get("chosen")
                    old_opts = old["decision"].get("options") or []
                    old_opt = old_opts[chosen] if isinstance(chosen, int) and 0 <= chosen < len(old_opts) else {}
                    old_targets = old_opt.get("targets") or []
                    target_index = old_targets[0].get("index") if old_targets else None
                    self_target = (any(p.get("idx") == target_index
                                       for p in old["decision"].get("me", {}).get("battlefield", []))
                                   or old_opt.get("label", "").endswith("yours)"))
                    face = "You (face)" if self_target else "Opponent (face)"
                    pick = next((i for i, option in enumerate(dec.get("options") or [])
                                 if option.get("label") == face), dec.get("heuristic_default", 0))
                    src = "recorded Blaze creature controller"
                else:
                    intent = target_intent(dec, kept, ri)
                    pick, src = intent if intent else engine_default(dec)
            elif dec.get("type") == "sacrifice":
                intent = sacrifice_intent(dec, kept, ri)
                pick, src = intent if intent else engine_default(dec)
            elif engine_flags(dec) is not None:
                # A flags frame re-emits with the same decision_index until all its flags are in:
                # count what this one has been sent so far.
                fk = (frame_ident(dec), dec.get("decision_index"))
                pick, src = engine_default(dec, flag_sent.get(fk, 0))
                flag_sent[fk] = flag_sent.get(fk, 0) + 1
            else:
                pick, src = engine_default(dec)
            inserted.append(f"{frame_ident(dec)}<-{pick}({src})")
            resolved.append(pick)
            continue

        rd = kept[ri]["decision"]
        # SKIPPED CONVOKE-BODY FRAMES, VERIFIED (see _declined). The engine now chose the bodies itself;
        # the skip is lossless only if it tapped the very creatures the human picked. Saprolings share a
        # name, so board_key cannot see the difference -- compare by permanent NUMBER: the whole board
        # (name, number, tapped) must equal the recorded one, and each picked body must be tapped.
        if convoke_expect and rd.get("me", {}).get("battlefield") is not None \
                and dec.get("me", {}).get("battlefield") is not None:
            def _num_board(st):
                return sorted((str(pp.get("name")), pp.get("num", -1) if pp.get("num") is not None else -1,
                               bool(pp.get("tapped")))
                              for pp in st.get("me", {}).get("battlefield", []))
            tapped_now = {pp.get("num") for pp in dec["me"]["battlefield"] if pp.get("tapped")}
            missing = [(f, n) for f, n in convoke_expect if n is not None and n not in tapped_now]
            if missing or _num_board(rd) != _num_board(dec):
                rb, cb = _num_board(rd), _num_board(dec)
                only_ref = [f"{n}#{k}{'(T)' if t else ''}" for n, k, t in rb if (n, k, t) not in cb]
                only_now = [f"{n}#{k}{'(T)' if t else ''}" for n, k, t in cb if (n, k, t) not in rb]
                return True, "board-diverged", (
                    f"the convoke body the engine tapped automatically is not the one the reference picked "
                    f"at {convoke_expect[0][0]} (picked #{[n for _, n in convoke_expect]}, untapped now: "
                    f"{[n for _, n in missing]}); board at {frame_ident(dec)}: ref-only {only_ref} vs now "
                    f"{only_now}")
            convoke_expect = []
        # Translate the recording's ordinal for this frame into the replay's (see OrdinalMap). The
        # frame's own pick has not been applied yet, so its pins take effect from the NEXT replay.
        if rd.get("type") == "main_phase" and ordmap.learn(rd.get("main_ordinal"), dec.get("main_ordinal")):
            side = (side_channel_args(ref["decisions"], pin_lines=pin_lines, ordmap=ordmap)
                    + recording_rule_args(ref, orchard_tap))
            if collect is not None:
                collect["side"] = side
        # FIRST BOARD DIVERGENCE. The failure this file reports is wherever a recorded plan finally
        # stops matching -- which is a SYMPTOM, often turns after the cause. The line that actually
        # broke the game is the first frame whose board no longer matches the recording, so capture
        # it as it goes past and quote it in the verdict. Without this the report said only "the
        # BOARD differs" at the symptom frame, which is not something anyone can act on.
        if first_board_div is None and rd.get("me", {}).get("battlefield") is not None \
                and dec.get("me", {}).get("battlefield") is not None:
            rb, cb = board_key(rd), board_key(dec)
            if rb != cb:
                only_ref = [f"{n}{'(T)' if t else ''}" for n, t in rb if (n, t) not in cb]
                only_now = [f"{n}{'(T)' if t else ''}" for n, t in cb if (n, t) not in rb]
                first_board_div = (f"first board divergence at {frame_ident(dec)}: "
                                   f"ref-only {only_ref} vs now {only_now}")
        # Like-for-like opening-hand check, on the FIRST aligned frame only: comparing a mulligan
        # frame (hand at top level) against a post-draw main_phase frame (hand under me.hand) is
        # what used to report a bogus "8->0 cards" mulligan divergence.
        if not hand_checked and dec.get("me", {}).get("hand") and rd.get("me", {}).get("hand"):
            hand_checked = True
            cur_hand, ref_hand = hand_names(dec["me"]["hand"]), hand_names(rd["me"]["hand"])
            if cur_hand != ref_hand:
                return True, "mulligan", (
                    f"hand differs at {frame_ident(dec)} ({len(ref_hand)}->{len(cur_hand)} cards); "
                    f"the recorded game no longer occurs")

        rec = kept[ri]["chosen"]
        rec_list = rec if isinstance(rec, list) else [rec]
        if dec.get("type") == "main_phase":
            p = int(rec_list[0])
            # Record the prefix BEFORE this frame's own pick: replaying resolved[:prefix_len]
            # leaves the engine offering exactly this frame.
            frames.append({"turn": dec.get("turn"), "phase": dec.get("phase"),
                           "prefix_len": len(resolved), "ri": ri, "recorded_index": p})
            if p == -1:                      # pass / cast-nothing is always legal
                resolved.append(-1)
            else:
                rplans = rd.get("plans") or []
                # Anchor by each stored plan's own "index" FIELD, not array position: the viewer's
                # display cap (MTG_PLAY_PLANS_CAP) can save a TRUNCATED list while the recorded
                # pick keeps its REAL engine index (a hand-assembled line validated engine-side can
                # sit beyond the cap -- Mirrorwing s7_gi6 picks 223 of 412 with 200 saved), and a
                # repaired reference may carry that one beyond-cap plan appended. Positional lookup
                # is the fallback for pre-"index"-field references only.
                recorded = next((pp for pp in rplans if pp.get("index") == p), None)
                if recorded is None and rplans and "index" not in rplans[0]:
                    recorded = rplans[p] if 0 <= p < len(rplans) else None
                if recorded is None:
                    return True, "unresolvable", (
                        f"recorded pick {p} is not a plan in the reference's own list at "
                        f"{frame_ident(rd)} -- the reference itself is inconsistent")
                cur_plans = dec.get("plans") or []
                # REPLICATE COUNT: a sub-decision that moved from resolution into the plan. The
                # k-variants are identical by summary and cast multiset, so without a preference
                # find_plan would take the first (k=0) and silently turn "replicate twice" into
                # "replicate not at all". Reconstruct the intent from the reference's own frames.
                rep_want = replicate_intent(dec, kept, ri)
                rep_prefer = None
                if any("replicate_count" in a
                       for pp in cur_plans for a in (pp.get("actions") or [])):
                    def rep_prefer(pl, _want=rep_want):
                        for a in (pl.get("actions") or []):
                            if "replicate_count" not in a:
                                continue
                            nm = a.get("card")
                            if nm in _want:
                                if a["replicate_count"] != _want[nm]:
                                    return False
                            # No recorded frame for this cast: the reference predates the chooser,
                            # and what it played was the engine default of its day -- greedy MAX.
                            # Deliberately NOT "prefer k == 0": zero is the one count the old engine
                            # could never produce on its own, so defaulting to it would rewrite the
                            # saved line rather than reproduce it.
                            elif a["replicate_count"] != _max_rep_for(cur_plans, nm):
                                return False
                        return True
                # Which MDFC land FACE the recorded line played, by name, out of the reference's
                # own later boards (see mdfc_face_intent). None on every deck without one.
                face_want = mdfc_face_intent(kept, ri, recorded.get("land"))
                # Which land the recorded FETCH found (see fetch_intent). Applied only when the
                # current plans actually differ by fetch target, so it is inert everywhere else.
                fetch_want = None
                if len({pp.get("fetch_target") for pp in cur_plans
                        if pp.get("land") == recorded.get("land")}) > 1:
                    fetch_want = fetch_intent(recorded, kept, ri)
                if fetch_want:
                    _rep = rep_prefer
                    def rep_prefer(pl, _rep=_rep, _fw=fetch_want):
                        ft = pl.get("fetch_target")
                        return (ft is None or ft in _fw) and (_rep is None or _rep(pl))
                q = find_plan(recorded, cur_plans, recorded_index=p, prefer=rep_prefer,
                              mdfc_face=face_want)
                if q is None and rep_prefer is not None:
                    # The intended count is not affordable in the current enumeration (the payment
                    # path moved, so a count the old greedy reached may no longer be reserved).
                    # Fall back to the content match rather than declaring the plan gone -- and let
                    # the ordinary drift reporting speak if the line then plays out differently.
                    q = find_plan(recorded, cur_plans, recorded_index=p, mdfc_face=face_want)
                    if q is not None:
                        shifted.append(f"{frame_ident(dec)} replicate-count not reproducible")
                if q is None:
                    # SATISFIED EARLY: this recorded plan's casts were already made by an
                    # inserted free_cast frame answered from THIS plan's own recorded intent
                    # (see free_cast_intent / freecast_done). The card left the hand at combat
                    # time, so the plan is legitimately gone here and passing loses nothing.
                    # Only when the plan is NOTHING BUT those casts (no land, no extras) --
                    # anything still unplayed falls through and stays loud.
                    done = freecast_done.get(_tkey(dec), [])
                    plan_casts = sorted(recorded.get("casts") or [])
                    if (plan_casts and recorded.get("land") in (None, "", "none")
                            and plan_casts == sorted(done)):
                        vanished.append(f"{frame_ident(rd)}(casts made early by the free_cast "
                                        f"intent: {', '.join(plan_casts)})")
                        # Mark this frame's alignment entry so viewer_validate_check.js does not
                        # rebuild the recorded line here -- the cast already happened upstream,
                        # so validating it against THIS state is meaningless, not a regression.
                        if frames and frames[-1].get("ri") == ri:
                            frames[-1]["satisfied_early"] = True
                        resolved.append(-1)
                        ri += 1
                        continue
                    # Root-cause the miss before reporting it. If the hand at this frame is not
                    # the hand the reference recorded, a mid-game reshuffle (fetch/cantrip) moved
                    # the draws and the recorded line targets cards that are no longer there --
                    # the ACCEPTED shuffle-dead class (see antilife-reference-shuffle-alignment.md):
                    # only re-playing the game by hand can restore it. If the hand IS identical,
                    # the engine stopped offering a plan it used to offer for the same state --
                    # an ENUMERATION GAP, i.e. a real engine change to investigate.
                    cur_hand = hand_names(dec.get("me", {}).get("hand", []))
                    ref_hand = hand_names(rd.get("me", {}).get("hand", []))
                    where = (f"recorded plan {recorded.get('summary')!r} no longer enumerated at "
                             f"{frame_ident(rd)} (nplans {len(rplans)}->{len(cur_plans)})")
                    if ref_hand and cur_hand != ref_hand:
                        gone = sorted(set(ref_hand) - set(cur_hand))
                        new = sorted(set(cur_hand) - set(ref_hand))
                        return True, "shuffle-dead", (
                            f"{where}; hand differs (ref-only {gone} vs now {new}) -> a mid-game "
                            f"reshuffle moved the draws; only re-playing can restore this game")
                    # BOARD-AWARE classification (2026-08-25): "same state" cannot be asserted
                    # from hand equality alone -- an upstream payment that TAPPED differently
                    # (exactly what the mana-order overhaul changes) leaves an identical hand on
                    # a different board, where the recorded plan is legitimately unofferable
                    # (StompySurprise s11_gi10: the Lodge-untap plan gone because the Lodge is
                    # already tapped). That is the shuffle-dead shape, not an enumeration gap:
                    # only re-playing can restore the game. The gating ENUM-GAP class is reserved
                    # for a truly identical visible state.
                    if board_key(dec) != board_key(rd):
                        # NAME THE DELTA. "the BOARD differs" is not a diagnosis -- it was
                        # reported for months without anyone being able to act on it. The
                        # divergence is an upstream payment/decision, so the two boards' symmetric
                        # difference IS the lead: a tap-state-only delta points at mana ordering, a
                        # missing/extra permanent at a different line entirely.
                        rb, cb = board_key(rd), board_key(dec)
                        only_ref = [f"{n}{'(T)' if t else ''}" for n, t in rb if (n, t) not in cb]
                        only_now = [f"{n}{'(T)' if t else ''}" for n, t in cb if (n, t) not in rb]
                        same_perms = sorted(n for n, _ in rb) == sorted(n for n, _ in cb)
                        return True, "board-diverged", (
                            f"{where}; hand identical, board differs "
                            f"({'TAP STATE only' if same_perms else 'PERMANENTS differ'}): "
                            f"ref-only {only_ref} vs now {only_now} -> an upstream payment or "
                            f"decision diverged the game"
                            + (f"; {first_board_div}" if first_board_div else
                               "; boards matched at every earlier aligned frame"))
                    if TREASURE_PAY_COMPAT and (inserted or skipped):
                        # §2a compat: this replay is already LOOSE (defaults / collapsed frames
                        # upstream -- hidden state may have diverged invisibly). The pre-compat
                        # walk skated past such frames by defaulting them; hard-failing here
                        # would make the compat STRICTER than baseline on old references. Answer
                        # the engine default (pass) and let the walk complete -- the drift test
                        # on the final outcome (same won + win_turn) remains the arbiter.
                        inserted.append(f"{frame_ident(dec)}<--1(pass; recorded plan "
                                        f"unmatchable in loose replay)")
                        resolved.append(-1)
                        continue
                    caveat = ""
                    if inserted:
                        # A defaulted answer can diverge HIDDEN state (library order, exile) while
                        # leaving the hand identical -- then the gap may be that divergence, not
                        # the enumerator. Surface it so investigation starts at the right place.
                        caveat = (f"; CAVEAT: {len(inserted)} decision(s) the ref predates were "
                                  f"answered by default upstream (e.g. {inserted[0]}) -- a "
                                  f"differing default can diverge hidden state without changing "
                                  f"the hand")
                    return True, "unresolvable", (
                        f"{where}; hand IDENTICAL -> the engine no longer offers this plan for "
                        f"the same state (enumeration gap){caveat}")
                if q != p:
                    shifted.append(f"{frame_ident(dec)} {p}->{q}")
                for a in ((cur_plans[q] if 0 <= q < len(cur_plans) else {}).get("actions") or []):
                    if "replicate_count" in a:
                        honoured.add((_tkey(dec), a.get("card"), a["replicate_count"]))
                resolved.append(q)
        else:
            # Auxiliary decision (scry / reorder / discard / target / ...). These carry an
            # `options` list whose ENUMERATION ORDER is not part of the contract -- a reference
            # stores each option's full content, so re-anchor by content exactly like plans
            # (verbatim index only when either side lacks options). Hinata s12_gi11's T5
            # Preordain scry died on exactly this: pick 1 verbatim placed a different card on top
            # after the option order changed, and the drawn card diverged with NO shuffle involved.
            cur_opts = dec.get("options")
            ref_opts = rd.get("options")
            if isinstance(cur_opts, list) and isinstance(ref_opts, list) and cur_opts and ref_opts:
                for x in rec_list:
                    x = int(x)
                    # DECLINE IS A SENTINEL, NOT AN INDEX -- the same rule the plan branch above
                    # already applies (`if p == -1: pass / cast-nothing is always legal`). Every
                    # "Decline" / "Take nothing" / "Fetch nothing" button in the viewer pushes -1,
                    # and -1 does not name an option: the guard below correctly refuses to read
                    # ref_opts[-1], but then hands find_option a None that can never match, and the
                    # miss is reported as an ENUMERATION GAP -- i.e. as the engine having silently
                    # stopped offering a play. Latent until a human first declined something: of the
                    # 106 recorded `sacrifice` answers in references/, the 104 that TOOK the sacrifice
                    # all replayed and the 2 that declined both failed, which is the whole population.
                    # Both are Surtland Flinger, whose decline only became reachable from the GUI when
                    # `allow_decline` was surfaced earlier this session -- so the fix that let a human
                    # decline is what created an answer this replayer could not express.
                    if x < 0:
                        resolved.append(x)
                        continue
                    # Discard options retain hand indices after a card is removed, so
                    # their published indices can be sparse (for example 0, 2, 5).
                    if dec.get("type") == "discard":
                        rec_opt = next((o for o in ref_opts if o.get("index") == x), None)
                        old_pos = next((i for i, o in enumerate(ref_opts)
                                        if o.get("index") == x), None)
                        qpos = find_option(rec_opt, cur_opts, recorded_index=old_pos,
                                           source=dec.get("source"))
                        q = (cur_opts[qpos].get("index", qpos)
                             if qpos is not None else None)
                    else:
                        rec_opt = ref_opts[x] if 0 <= x < len(ref_opts) else None
                        q = find_option(rec_opt, cur_opts, recorded_index=x, source=dec.get("source"))
                    if q is None:
                        cur_hand = hand_names(dec.get("me", {}).get("hand", []))
                        ref_hand = hand_names(rd.get("me", {}).get("hand", []))
                        where = (f"recorded option {option_key(rec_opt)!r} no longer offered at "
                                 f"{frame_ident(rd)} (noptions {len(ref_opts)}->{len(cur_opts)})")
                        if ref_hand and cur_hand != ref_hand:
                            return True, "shuffle-dead", (
                                f"{where}; hand differs -> a mid-game reshuffle moved the draws; "
                                f"only re-playing can restore this game")
                        return True, "unresolvable", (
                            f"{where}; the option content (looked cards / targets) is no longer "
                            f"available -> upstream hidden state diverged")
                    if q != x:
                        shifted.append(f"{frame_ident(dec)} {x}->{q}")
                    resolved.append(q)
            elif (isinstance(dec.get("candidates"), list) and isinstance(rd.get("candidates"), list)
                  and dec.get("candidates") and rd.get("candidates")):
                # A TUTOR frame (tutor_etb): `candidates` is a list of {index, name}, and its ORDER
                # is the provider's ranking -- not part of the contract either (Prevent Damage's
                # Living Wish ranking, 2026-09-29, moved Rhox Faithmender off index 0). Fetching is
                # BY NAME, so re-anchor the recorded pick by its name; the verbatim index is kept
                # when the name still sits there (or the frame has no names), and -1 (decline)
                # stays a sentinel. A recorded name that is no longer offered falls back to the
                # verbatim index, i.e. exactly the old behaviour, and the drift test decides.
                for x in rec_list:
                    x = int(x)
                    q = remap_candidate_index(x, rd["candidates"], dec["candidates"])
                    if q != x:
                        shifted.append(f"{frame_ident(dec)} {x}->{q}")
                    resolved.append(q)
            else:
                resolved += [int(x) for x in rec_list]
        ri += 1
    return True, "unresolvable", f"replay did not terminate within 400 decisions ({len(resolved)} picks sent)"


NORMAL_CAP_POSITIONS = "65536"   # the actual viewer bound, never an unbounded retry
_NORMAL_CAP_FAILURES = {"play", "unresolvable", "board-diverged"}


def _normal_cap_retry(path):
    """One isolated parser + engine, each at most 4 GiB address space.

    Called serially AFTER the parallel pool has drained. The parser must be
    capped too: its uncapped-emission JSON is larger than the engine's frame.
    The enclosing run's whole-session guard protects their combined memory.
    """
    env = dict(os.environ, MTG_BIN=MTG, MTG_REPLAY_VALVE_POSITIONS=NORMAL_CAP_POSITIONS,
               MTG_REPLAY_AS_CAP_MB="4096")
    cmd = ["/bin/sh", "-c", 'ulimit -v 4194304 && exec "$@"', "sh", sys.executable,
           os.path.abspath(__file__), "--normal-cap-retry", path]
    fd = _jobserver_fd()
    if fd is not None:
        os.read(fd, 1)
    try:
        p = subprocess.run(cmd, capture_output=True, text=True, env=env)
    finally:
        if fd is not None:
            os.write(fd, b"+")
    try:
        payload = json.loads(p.stdout)
    except (ValueError, TypeError) as e:
        raise ValueError(f"retry rc={p.returncode}, malformed/incomplete result: {e}; "
                         f"{p.stderr[-240:]}") from e
    if not isinstance(payload, dict):
        raise ValueError("retry returned a malformed result envelope")
    # Keep valid telemetry even when this attempt failed; the parent counts all
    # attempted work, not just successful retries. The actual exit code is ours.
    payload["returncode"] = p.returncode
    payload["stderr_tail"] = p.stderr[-240:]
    return payload


def _retry_truncated_failure(path, result, metadata, collect=None):
    """Promote only a complete, exact-outcome replay at the real viewer cap."""
    if (not result[0] or result[1] not in _NORMAL_CAP_FAILURES
            or not metadata.get("truncated")
            or float(VALVE_POSITIONS) <= 0 or float(VALVE_POSITIONS) >= float(NORMAL_CAP_POSITIONS)):
        return result
    accounted = False
    with _replay_stats_lock:
        _replay_stats["isolated_retries"] = _replay_stats.get("isolated_retries", 0) + 1
    try:
        payload = _normal_cap_retry(path)
        stats = payload["stats"]
        if (not isinstance(stats, dict) or any(type(stats.get(key)) is not int or stats[key] < 0
                                             for key in ("steps", "fallbacks"))):
            raise ValueError("retry returned incomplete replay telemetry")
        with _replay_stats_lock:
            for key in ("steps", "fallbacks"):
                _replay_stats[key] += stats[key]
        accounted = True
        retry = payload["result"]
        stream = payload["collect"]
        terminal = payload["terminal"]
        with open(path) as f:
            ref = json.load(f)
        expected = {"won": ref.get("won"), "win_turn": ref.get("win_turn")}
        deckdir = os.path.dirname(os.path.relpath(path, "references"))
        if deckdir.startswith("suboptimal/"):
            deckdir = deckdir[len("suboptimal/"):]
        deck, prof = DECKS.get(deckdir, (None, None))
        if (payload.get("returncode") != 0 or payload.get("path") != path
                or payload.get("valve") != NORMAL_CAP_POSITIONS
                or not isinstance(retry, list) or len(retry) != 3
                or retry[0] is not True or retry[1] not in ("ok", "repaired")
                or not isinstance(retry[2], str) or terminal != expected
                or not isinstance(stream, dict) or stream.get("valve") != NORMAL_CAP_POSITIONS
                or deck is None or stream.get("deck") != deck or stream.get("prof") != prof
                or stream.get("seed") != ref.get("seed") or stream.get("gi") != ref.get("game_index")
                or not isinstance(stream.get("resolved"), list)
                or any(type(pick) is not int for pick in stream["resolved"])):
            raise ValueError("retry did not reproduce the reference's exact line/outcome and resolved stream")
        if collect is not None:
            collect.clear(); collect.update(stream)
        return True, "repaired", (f"reproduced at the viewer's {NORMAL_CAP_POSITIONS}-position bound "
                                   f"after the truncated {VALVE_POSITIONS}-position replay failed "
                                   f"({result[1]}); {retry[2]}")
    except (OSError, ValueError, TypeError, KeyError) as e:
        if not accounted:
            with _replay_stats_lock:
                _replay_stats["isolated_incomplete"] = _replay_stats.get("isolated_incomplete", 0) + 1
        return result[0], result[1], (f"{result[2]}; isolated viewer-bound retry FAILED "
                                     f"(still gating): {str(e)[:400]}")


def check_reference_with_retry(path, collect=None):
    """Serial entrypoint shared by resolved-stream consumers and the CLI."""
    metadata = {}
    result = check_reference(path, collect=collect, metadata=metadata)
    return _retry_truncated_failure(path, result, metadata, collect=collect)


def _emit_normal_cap_retry(path):
    # The parent set this BEFORE module import; never recurse through the service.
    if VALVE_POSITIONS != NORMAL_CAP_POSITIONS or AS_CAP_MB != 4096:
        raise ValueError("isolated retry requires the fixed viewer cap and 4 GiB engine cap")
    collect, metadata = {}, {}
    result = check_reference(path, collect=collect, metadata=metadata)
    print(json.dumps({"path": path, "valve": VALVE_POSITIONS, "result": result,
                      "terminal": metadata.get("terminal"), "collect": collect,
                      "stats": {key: _replay_stats[key] for key in ("steps", "fallbacks")}}))
    return 0 if result[0] and result[1] in ("ok", "repaired") else 1


def emit_resolved(paths):
    """--emit-resolved <ref.json>...: print this walk's ALIGNMENT as JSON, one object per line.

    Consumed by test/viewer_validate_check.js so that check replays the same content-resolved
    stream this one does rather than the recording's raw positional indices. Fields: the replay
    invariants (deck/prof/seed/gi/force/side/mt/valve), `resolved` (the full pick stream), and
    `frames` (each aligned main_phase frame's turn/phase and its prefix_len into `resolved`).

    `valve` IS A REPLAY INVARIANT, not a diagnostic, and shipping it is what keeps the two checks
    honest: `resolved` holds positional indices into the menu the engine enumerated, so a consumer
    that replays the same stream under a different plan-space bound addresses DIFFERENT plans. It is
    8192 for ordinary replay and 65536 for the isolated viewer-bound retry. A null value only
    means the walk was explicitly called without a bound override.
    """
    for path in paths:
        c = {}
        ok, kind, detail = check_reference_with_retry(path, collect=c)
        print(json.dumps({"path": path, "ok": ok, "kind": kind, "detail": detail,
                          "deck": c.get("deck"), "prof": c.get("prof"), "seed": c.get("seed"),
                          "gi": c.get("gi"), "force": c.get("force"), "side": c.get("side", []),
                          "mt": c.get("mt"), "valve": c.get("valve"),
                          "resolved": c.get("resolved", []),
                          "frames": c.get("frames", [])}))
    return 0


# Per-reference wall seconds from the last threaded sweep, used only to schedule the next one
# most-expensive-first. Regenerable scratch (gitignored test/logs/); a missing or corrupt file just
# means path order with unknown refs first.
REF_TIMES = os.path.join("test", "logs", "viewer_protocol_ref_times.json")


def _load_ref_times():
    try:
        with open(REF_TIMES) as f:
            d = json.load(f)
        return {k: float(v) for k, v in d.items()}
    except (OSError, ValueError, AttributeError, TypeError):
        return {}


def _save_ref_times(prev, new):
    merged = dict(prev)          # keep refs this run did not touch (--only, --sample)
    merged.update(new)
    try:
        os.makedirs(os.path.dirname(REF_TIMES), exist_ok=True)
        tmp = REF_TIMES + ".tmp"
        with open(tmp, "w") as f:
            json.dump(merged, f, indent=0, sort_keys=True)
        os.replace(tmp, REF_TIMES)
    except OSError as e:
        print(f"[ref times not saved: {e}]", file=sys.stderr)


# SHARED CPU TOKENS (MTG_JOBSERVER=<fifo>, see src/runner/BatchRunner.cpp JobServer). test/regression.sh
# runs this sweep CONCURRENTLY with the tier's game batch, and both draw from one FIFO of N tokens: a
# reference walk holds one token for its whole chain (its replay child and this thread's parsing are one
# core between them), so batch games + walks never exceed N, and whichever side still has work absorbs
# the tokens the other has stopped using. Scheduling only: a walk's verdict cannot depend on when it ran.
# The per-ref time recorded below starts AFTER the token is held, so it stays a cost, not a queue wait.
_JOBSERVER_FD = None


def _jobserver_fd():
    global _JOBSERVER_FD
    p = os.environ.get("MTG_JOBSERVER")
    if not p or os.name != "posix":
        return None
    if _JOBSERVER_FD is None:
        _JOBSERVER_FD = os.open(p, os.O_RDWR)   # RDWR: never blocks on open, never sees EOF
    return _JOBSERVER_FD


def _timed_check(path):
    fd = _jobserver_fd()
    if fd is not None:
        os.read(fd, 1)                          # blocks until a token is free (any byte is one)
    try:
        t0 = time.monotonic()
        metadata = {}
        r = check_reference(path, metadata=metadata)
        return r, round(time.monotonic() - t0, 2), metadata
    finally:
        if fd is not None:
            os.write(fd, b"+")


def main():
    if "--normal-cap-retry" in sys.argv[1:]:
        i = sys.argv.index("--normal-cap-retry")
        return _emit_normal_cap_retry(sys.argv[i + 1])
    if "--emit-resolved" in sys.argv[1:]:
        i = sys.argv.index("--emit-resolved")
        return emit_resolved([a for a in sys.argv[i + 1:] if not a.startswith("--")])
    # RECURSIVE, with the aspirational trees excluded BY NAME rather than by depth.
    #
    # This glob used to be deliberately ONE LEVEL, to keep the knowingly-beatable
    # references/suboptimal/<deck>/… games out of a gate they would permanently drift against. But
    # depth is the wrong instrument for that distinction, and it silently acquired a second meaning:
    # CLAUDE.md's archive convention puts a VERSIONED list's references at
    # references/<Deck>/v<N>-<slug>/ -- exactly the depth the one-level glob excluded -- so a
    # reference played on a version list was gated by nothing. The KittyEquipment v2 T3 win was the
    # first, found only because the user asked whether their references still matched.
    #
    # Excluding by NAME keeps the suboptimal/optimal carve-out exact while making the enumeration
    # depth-proof: a reference cannot fall out of the gate by sitting one level deeper than someone
    # remembered to glob. Anything we then cannot resolve a deck for is reported LOUDLY (see the
    # "unknown deck dir" branch), never skipped -- which is the property that matters, because the
    # whole point of this sweep is to leverage every game the user has hand-played.
    #
    # references/suboptimal/ IS replayed too (USER 2026-10-22: "Suboptimal games could be replayed as
    # well with the expectation that we strictly beat them"). The carve-out existed on the theory that
    # a knowingly-beatable game would show as permanent drift -- but this sweep replays the HUMAN's
    # recorded line by intent, so a suboptimal line reproduces exactly like any other, and a drift on
    # one is the same engine defect it is anywhere else. "Strictly beat" is the search-vs-human
    # question, which is ref_bench.py --suboptimal --require-beat's job (regression.sh runs both).
    refs = sorted(p for p in glob.glob("references/**/claude_s*_gi*.json", recursive=True)
                  if not p.startswith("references/optimal/"))
    superseded = [p for p in refs if _superseded_suboptimal(p)]
    if superseded:
        print(f"[{len(superseded)} suboptimal ref(s) superseded by a proper reference for the same game, "
              f"not replayed: {', '.join(p[len('references/suboptimal/'):] for p in superseded)}]")
        refs = [p for p in refs if p not in superseded]
    if not refs:
        print("no reference games found under references/")
        return 0
    # --only <substr>: run just the references whose path contains <substr>. The sweep is the only
    # tool that can say whether a given change moved a given reference, and without a filter the
    # answer costs a 30-minute whole-corpus run -- which makes the obvious A/B (flip my lever, is
    # THIS ref still drifting?) too expensive to do, so it does not get done. Read-only and purely
    # a selection: it cannot touch references/, and the full sweep is unchanged when absent.
    if "--only" in sys.argv[1:]:
        # COMMA-SEPARATED alternatives, so investigating several decks at once is ONE pooled run
        # over all their references rather than a run per deck. A loop of per-deck invocations
        # strands cores on each one's own tail (CLAUDE.md: pool into one queue, one tail) -- here
        # that was 4 decks' 77 references, where the per-deck split idles --threads on the 3-ref
        # deck while the 38-ref deck is still going. Commas, not pipes: these are PATH fragments,
        # which cannot contain a comma, unlike the card names the --full-enum spec carries.
        pats = [s for s in sys.argv[sys.argv.index("--only") + 1].split(",") if s]
        refs = [p for p in refs if any(s in p for s in pats)]
        print(f"[only: {len(refs)} ref(s) matching {', '.join(repr(s) for s in pats)}]")
        if not refs:
            return 0
    # SAMPLE mode (--sample / VIEWER_PROTOCOL_SAMPLE): one reference per deck dir. Historical: the
    # serial per-step replay was multi-minute, so regression sampled. With --threads the FULL sweep
    # is seconds and test/regression.sh runs it strict in regression mode; sample mode remains for
    # the quickest possible ad-hoc sanity. Picks the first ref per deck for determinism.
    if "--sample" in sys.argv[1:] or os.environ.get("VIEWER_PROTOCOL_SAMPLE"):
        # The sample = one ref per deck (archetype coverage) + every PINNED ref. PROMOTE-ON-CATCH:
        # if the OVERNIGHT full sweep ever flags a contract-fail on a ref the sample missed, add that
        # ref's relative path here so regression catches it early. Paths are relative to references/.
        PINNED = set()   # e.g. {"Hinata/claude_s1_gi0.json"}  -- grows as overnight surfaces gaps
        seen, sampled = set(), []
        for p in refs:
            # Key on the full reference DIR, not just the deck segment, so each VERSION of a deck
            # gets its own sample. A version list is a different decklist played by the same name;
            # sampling by deck alone would cover the shipping list and silently drop every
            # archived-list reference from sample mode.
            rel = p[len("references/"):]
            deck = os.path.dirname(rel) or rel
            if deck not in seen or rel in PINNED:
                seen.add(deck); sampled.append(p)
        refs = sampled
        print(f"[sample mode: {len(refs)} refs (one per deck + {len(PINNED)} pinned) "
              f"-- full sweep runs in overnight]")
    # --threads N: references are independent (each is its own chain of engine spawns), so the
    # sweep parallelises trivially. Results are collected and printed in ref order, so output and
    # exit code are identical at any thread count. Default 1 preserves the historical behaviour;
    # the regression harness passes its own thread count to fit the full sweep in its budget.
    threads = 1
    for i, a in enumerate(sys.argv[1:]):
        if a == "--threads" and i + 2 <= len(sys.argv[1:]):
            threads = max(1, int(sys.argv[1:][i + 1]))
        elif a.startswith("--threads="):
            threads = max(1, int(a.split("=", 1)[1]))
    counts = {k: 0 for k in ("ok", "repaired", "beaten", "play", "shuffle-dead", "board-diverged",
                             "unresolvable", "mulligan", "contract")}
    LABEL = {"ok": "ok            ", "repaired": "repaired      ", "beaten": "beaten        ",
             "play": "play-drift    ",
             "shuffle-dead": "shuffle-dead  ", "board-diverged": "BOARD-DIVERGED", "unresolvable": "ENUM-GAP      ",
             "mulligan": "mull-drift    "}
    if threads > 1:
        # MOST EXPENSIVE FIRST (USER 2026-11-05). Submitted in path order, the pool spent its last
        # minutes with one or two slow replays running alone on an otherwise idle box (an EDF ref at
        # the end of an 8-minute sweep). Longest-first lets the slow chains overlap the short ones.
        # Cost = this ref's wall time from the previous run (REF_TIMES); a ref with no recorded time
        # goes first, larger file first. Only the SUBMISSION order changes: results are still printed
        # in ref order, so output and exit code are unchanged.
        prev = _load_ref_times()
        order = sorted(range(len(refs)),
                       key=lambda i: (refs[i] in prev, -prev.get(refs[i], 0.0),
                                      -os.path.getsize(refs[i])))
        from concurrent.futures import ThreadPoolExecutor
        with ThreadPoolExecutor(max_workers=threads) as ex:
            timed = dict(zip(order, ex.map(_timed_check, [refs[i] for i in order])))
        results = [timed[i][0] for i in range(len(refs))]
        metadata = [timed[i][2] for i in range(len(refs))]
        _save_ref_times(prev, {refs[i]: timed[i][1] for i in range(len(refs))})
    else:
        timed = [_timed_check(p) for p in refs]
        results = [item[0] for item in timed]
        metadata = [item[2] for item in timed]
    # Never move these retries into a worker: only one large JSON parser/engine
    # pair may run, after all ordinary parallel replay children have closed.
    results = [_retry_truncated_failure(path, result, meta)
               for path, result, meta in zip(refs, results, metadata)]
    orchard_repaired = 0
    for path, (c_ok, kind, detail) in zip(refs, results):
        rel = path[len("references/"):]
        if c_ok and kind == "repaired" and detail.startswith(ORCHARD_REPAIR_TAG):
            orchard_repaired += 1
        if not c_ok:
            print(f"  CONTRACT-FAIL {rel}: {detail}"); counts["contract"] += 1
        else:
            print(f"  {LABEL[kind]}{rel}: {detail}"); counts[kind] += 1
    print(f"\nViewer protocol: {counts['ok']} ok, {counts['repaired']} repaired, {counts['beaten']} beaten, "
          f"{counts['play']} play-drift, {counts['shuffle-dead']} shuffle-dead, "
          f"{counts['board-diverged']} board-diverged, "
          f"{counts['unresolvable']} enum-gap, {counts['mulligan']} mull-drift, "
          f"{counts['contract']} contract-fail  ({len(refs)} refs)")
    if orchard_repaired:
        print(f"  of the repaired: {orchard_repaired} {ORCHARD_REPAIR_TAG} -- recorded before Forbidden Orchard's tap "
              f"trigger; replayed by tapping each Orchard at main-1 start / on entry (the fallback repair)")
    if INTERACTIVE_REPLAY:
        print(f"Interactive replay: {_replay_stats['fallbacks']} stateless fallbacks "
              f"in {_replay_stats['steps']} steps")
        if _replay_stats.get("isolated_retries"):
            print(f"  included {_replay_stats['isolated_retries']} isolated viewer-bound retry attempt(s); "
                  f"{_replay_stats.get('isolated_incomplete', 0)} lacked complete step telemetry")
    if counts["repaired"]:
        print("  repaired     = recorded line REPRODUCED after repairing stale indices / answering decision")
        print("                 points the reference predates. Not a regression; no action (never ask the user to re-save)")
    if counts["beaten"]:
        print("  beaten       = a SUBOPTIMAL reference replayed to an EARLIER win than the user's recorded line --")
        print("                 the expectation for that tree (strictly beat it). Not a regression")
    if counts["play"]:
        print("  play-drift   = the recorded line replays to a DIFFERENT outcome -> a real behaviour change")
    if counts["shuffle-dead"]:
        print("  shuffle-dead = a mid-game reshuffle moved the draws; the recorded line targets cards no")
        print("                 longer drawn. An AGENT must root-cause what moved the shuffle and restore the replay")
    if counts["unresolvable"]:
        print("  ENUM-GAP     = the hand is IDENTICAL yet a previously-offered plan is no longer enumerated:")
        print("                 the engine changed under the same state. Investigate before re-saving anything")
    if counts["mulligan"]:
        print("  mull-drift   = engine now opens a different hand -> recorded choices don't apply; NOT a play regression")
    if counts["contract"]:
        return 1
    # --strict additionally gates on the categories that indicate the ENGINE moved under a
    # recorded game: play-drift and enum-gap. shuffle-dead and mull-drift are accepted classes
    # the player can't steer, so they never gate.
    #
    # BOARD-DIVERGED gates too. It is the class split OUT of shuffle-dead (USER 2026-09-08: "Shuffle
    # dead doesn't exist as long as we don't touch the shuffle mechanics. If the reference doesn't
    # work, please fix it") precisely because its hand is identical, i.e. no reshuffle -- the engine
    # (or this checker) diverged the recorded game upstream. Left non-gating, StompySurprise v1
    # s11_gi10 sat red from d2c12344 on, documented as "owed a USER re-save"; it was a checker
    # ordinal-anchoring defect (see OrdinalMap).
    return 1 if (STRICT and (counts["play"] or counts["unresolvable"] or counts["board-diverged"])) else 0


if __name__ == "__main__":
    sys.exit(main())
