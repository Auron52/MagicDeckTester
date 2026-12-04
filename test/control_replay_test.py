#!/usr/bin/env python3
"""Test of scripts/control_replay.py (control-scoring stage 2, the prefix-replay driver;
docs/design/control-mode-stage2-report.md) and of the deck_compare.py control guard (section 8).

Covers, on synthetic data (no engine, no build): the [ctrl-sched] parser; the timing rules (credited round =
turn_number, injection turn = +0 on the play / +1 on the draw, opposite gauntlet parity; V8's logic); the event ->
effect mapping on Enchanted Evening's real card data (Parallax Wave exile-until and its return round, the Wave +
Opalescence loop, the Enchanted Evening + Opalescence land lock, Calming Verse and Force of Vigor with and without
Enchanted Evening on the battlefield, Oblivion Ring's return, the Sterling Grove rule, a same-round self-loop as one
interval); the target=self drop; the T_k >= W drop; prefix keys and the "without kind X" keys; screening rule 1,
the S2 unwon-base rule, the early-stop cap (both modes), cache adequacy and the implied-by-parent rule; the pooled
manifest's pairing contract; ingest -> cache -> assemble -> control_score round trip; V1 (an empty schedule gives
E == W exactly), V3 (a skip lock gives E == L), V4 (appending an effect never raises E, with shared prefix cells);
and the guard's three cases plus its refusal text.

    python3 test/control_replay_test.py
"""
import json
import math
import os
import random
import shutil
import subprocess
import sys
import tempfile
import types

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import control_replay as cr  # noqa: E402
import control_score as cs  # noqa: E402
import control_card_class as ccc  # noqa: E402

FAILS = []
EPS = 1e-9


def check(cond, what, detail=None):
    print(("ok    " if cond else "FAIL  ") + what)
    if not cond:
        FAILS.append(what)
        if detail is not None:
            print("      %s" % str(detail).replace("\n", "\n      "))


CARDS = ccc.load_cards()
EE = "decks/Enchanted Evening"
INFO = cr.deck_card_info(EE, CARDS)


def L(r, card, num, ev, tgt="none", side="own", otp=0, gi=1, job="ee__ctrl", detail="ctrl:own"):
    return ("[ctrl-sched] job=%s gi=%d seed=%d otp=%d round=%d side=%s card=%s num=%d event=%s target=%s detail=%s"
            % (job, gi, 8200001 + gi, otp, r, side, card, num, ev, tgt, detail))


# v5 Q5 (2026-12-04): the tests below were written against the pre-Q5 schedule, so every legacy call builds it
# (with_perms=False, exactly the old schedule); test_ee_perms exercises the Q5 emission through Q5_BUILD.
Q5_BUILD = cr.build_effects


def _legacy_build(*a, **k):
    a = list(a)
    if len(a) >= 8:
        a[7] = False
    else:
        k["with_perms"] = False
    return Q5_BUILD(*a, **k)


cr.build_effects = _legacy_build


def effects(lines, otp, w, info=INFO, inc=False):
    evs = cr.parse_sched(lines)
    lst = evs[next(iter(evs))] if evs else []
    return cr.build_effects(lst, otp, w, info, inc)


def specs(eff):
    return [(e["round"], e["inject"], e["kind"], e["spec"]) for e in eff]


# -------------------------------------------------------------------------------------------------------------------

REAL_LINES = [
    '[ctrl-sched] job=enchanted_evening__ctrl gi=1 seed=8200002 otp=1 round=2 side=own card=Oblivion Ring num=25 event=enter target=none detail=ctrl:own',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=1 seed=8200002 otp=1 round=5 side=own card=Sterling Grove num=38 event=enter target=none detail=ctrl:own',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=1 seed=8200002 otp=1 round=6 side=own card=Parallax Wave num=30 event=enter target=none detail=ctrl:own',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=1 seed=8200002 otp=1 round=7 side=own card=Enchanted Evening num=4 event=enter target=none detail=ctrl:own',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=1 seed=8200002 otp=1 round=8 side=own card=Sterling Grove num=38 event=leave target=none detail=ctrl:own,why:left,to:graveyard',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=1 seed=8200002 otp=1 round=8 side=own card=Opalescence num=26 event=enter target=none detail=ctrl:own',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=1 seed=8200002 otp=1 round=8 side=opp card=Parallax Wave num=30 event=activate target=self detail=ability:fade_exile,hit:30,hit_card:Parallax_Wave,hit_ctrl:own,hit_self:1,linked:1,token:0,fade_left:2',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=1 seed=8200002 otp=1 round=9 side=own card=Parallax Wave num=30 event=activate target=self detail=ability:fade_exile,hit:25,hit_card:Oblivion_Ring,hit_ctrl:own,hit_self:0,linked:1,token:0,fade_left:3',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=1 seed=8200002 otp=1 round=9 side=own card=Oblivion Ring num=25 event=leave target=none detail=ctrl:own,why:left,to:exile',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=1 seed=8200002 otp=1 round=9 side=own card=Enchanted Evening num=4 event=leave target=none detail=ctrl:own,why:game_end',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=1 seed=8200002 otp=1 round=9 side=own card=Opalescence num=26 event=leave target=none detail=ctrl:own,why:game_end',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=1 seed=8200002 otp=1 round=9 side=own card=Parallax Wave num=30 event=leave target=none detail=ctrl:own,why:game_end',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=2 side=own card=Sterling Grove num=36 event=enter target=none detail=ctrl:own',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=4 side=own card=Parallax Wave num=30 event=enter target=none detail=ctrl:own',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=4 side=own card=Parallax Wave num=30 event=activate target=opp detail=ability:fade_exile,hit:500000,hit_card:2/2_Creature,hit_ctrl:opp,hit_self:0,linked:1,token:1,fade_left:4',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=5 side=own card=Opalescence num=26 event=enter target=none detail=ctrl:own',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=5 side=opp card=Parallax Wave num=30 event=activate target=self detail=ability:fade_exile,hit:36,hit_card:Sterling_Grove,hit_ctrl:own,hit_self:0,linked:1,token:0,fade_left:2',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=5 side=opp card=Sterling Grove num=36 event=leave target=none detail=ctrl:own,why:left,to:exile',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=5 side=opp card=Parallax Wave num=30 event=activate target=opp detail=ability:fade_exile,hit:500001,hit_card:2/2_Creature,hit_ctrl:opp,hit_self:0,linked:0,token:1,fade_left:1',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=5 side=opp card=Parallax Wave num=30 event=activate target=self detail=ability:fade_exile,hit:30,hit_card:Parallax_Wave,hit_ctrl:own,hit_self:1,linked:1,token:0,fade_left:0',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=5 side=opp card=Sterling Grove num=36 event=enter target=none detail=ctrl:own',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=5 side=opp card=Parallax Wave num=30 event=activate target=self detail=ability:fade_exile,hit:36,hit_card:Sterling_Grove,hit_ctrl:own,hit_self:0,linked:1,token:0,fade_left:4',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=5 side=opp card=Sterling Grove num=36 event=leave target=none detail=ctrl:own,why:left,to:exile',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=5 side=opp card=Parallax Wave num=30 event=activate target=opp detail=ability:fade_exile,hit:500002,hit_card:2/2_Creature,hit_ctrl:opp,hit_self:0,linked:0,token:1,fade_left:3',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=5 side=opp card=Parallax Wave num=30 event=activate target=self detail=ability:fade_exile,hit:30,hit_card:Parallax_Wave,hit_ctrl:own,hit_self:1,linked:1,token:0,fade_left:2',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=5 side=opp card=Sterling Grove num=36 event=enter target=none detail=ctrl:own',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=6 side=own card=Opalescence num=27 event=enter target=none detail=ctrl:own',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=6 side=own card=Opalescence num=26 event=leave target=none detail=ctrl:own,why:game_end',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=6 side=own card=Sterling Grove num=36 event=leave target=none detail=ctrl:own,why:game_end',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=6 side=own card=Parallax Wave num=30 event=leave target=none detail=ctrl:own,why:game_end',
    '[ctrl-sched] job=enchanted_evening__ctrl gi=3 seed=8200004 otp=1 round=6 side=own card=Opalescence num=27 event=leave target=none detail=ctrl:own,why:game_end',
]


def test_real_lines():
    """Real engine lines (cm-sched's build 9f3fbcd96, 10 Enchanted Evening games at d3 b10, gi 1 and 3): the Wave
    exiling our own Sterling Grove and itself inside the end-step loop shows as continuous presence; game-end
    closes; the passive opponent's tokens are census only."""
    by = cr.parse_sched(REAL_LINES)
    g3 = by[("enchanted_evening__ctrl", 3)]
    eff, cen = cr.build_effects(g3, 1, 6, INFO)
    check(specs(eff) == [(4, 4, "removal", "wave:4"),
                         (5, 5, "lock_piece", "exile:5-15:creature:loop:at=start+combat:via=wave")] and cen["activate"] == 7
          and cen["game_end"] == 4, "real gi 3 (on the play, W 6): Wave r4, loop r5 with the Grove flickered",
          (specs(eff), cen))
    g1 = by[("enchanted_evening__ctrl", 1)]
    eff, cen = cr.build_effects(g1, 1, 9, INFO)
    check(specs(eff) == [(2, 2, "removal", "exile_until:2:nonland:big:ret=9"),
                         (6, 6, "removal", "wave:6"),
                         (8, 8, "lock_piece", "exile:8-15:creature:loop:at=start+combat:via=wave"),
                         (8, 8, "land_destruction", "zero_toughness:8-15:land")],
          "real gi 1 (W 9): O-Ring r2 back when our Wave exiles it r9, Wave r6, loop + EE/Opal lands r8",
          specs(eff))


def test_parser():
    ev = cr.parse_sched_line(L(3, "Parallax Wave", 10, "enter"))
    check(ev["card"] == "Parallax Wave" and ev["round"] == 3 and ev["num"] == 10 and ev["otp"] == 0
          and ev["gi"] == 1 and ev["seed"] == 8200002, "parser: card name with a space, ints converted")
    check(ev["detail"] == "ctrl:own" and ev["kv"] == {"ctrl": "own"}, "parser: detail as key:value pairs", ev)
    ev = cr.parse_sched_line(L(3, "Calming Verse", 5, "resolve", "opp",
                               detail="opp_left:3,own_left:0,why:x=y z"))
    check(ev["kv"]["opp_left"] == "3" and ev["detail"].endswith("x=y z"), "parser: detail runs to the end of the "
                                                                         "line (may hold '=' and spaces)", ev)
    check(cr.parse_sched_line("[ctrl-inject] {}") is None and cr.parse_sched_line("burn: played=1") is None,
          "parser: other lines ignored")
    ev2 = cr.parse_sched_line("[ctrl-sched] job=j gi=0 seed=1 otp=1 round=2 side=opp card=Force of Vigor num=7 "
                              "event=resolve target=opp")
    check(ev2["side"] == "opp" and ev2["target"] == "opp" and "detail" not in ev2, "parser: no detail key")
    ev3 = cr.parse_sched_line('[ctrl-sched] {"job":"j","gi":2,"round":4,"card":"Opalescence","num":3,'
                              '"event":"enter","otp":1}')
    check(ev3["card"] == "Opalescence" and ev3["target"] == "none", "parser: JSON payload form tolerated")
    try:
        cr.parse_sched_line("[ctrl-sched] job=j gi=0 round=1 card=X num=1 event=explode target=none")
        check(False, "parser: unknown event refused")
    except ValueError:
        check(True, "parser: unknown event refused")
    by = cr.parse_sched([L(3, "Opalescence", 1, "enter", gi=0), L(3, "Opalescence", 2, "enter", gi=1), "noise"])
    check(sorted(by) == [("ee__ctrl", 0), ("ee__ctrl", 1)], "parser: grouped by (job, gi)")


def test_timing():
    check(cr.inject_turn(4, True) == 4 and cr.inject_turn(4, False) == 5, "injection turn: +0 play, +1 draw")
    check(cr.gauntlet_parity(True) == "draw" and cr.gauntlet_parity(False) == "play", "opposite gauntlet parity")
    # V8 logic: an instant on the opponent's turn while we are on the draw is credited turn_number and injected +1
    eff, _ = effects([L(4, "Force of Vigor", 30, "resolve", "opp", side="opp", otp=0)], 0, 9)
    check(specs(eff) == [(4, 5, "removal", "destroy:5:artifact:big;destroy:5:enchantment:big")],
          "V8: opp-turn instant on the draw: T = turn_number 4, injected on the gauntlet's turn 5", specs(eff))
    eff, _ = effects([L(4, "Force of Vigor", 30, "resolve", "opp", side="opp", otp=1)], 1, 9)
    check(specs(eff)[0][:2] == (4, 4), "V8: on the play the same event is injected on turn 4")
    g = {"otp": 0, "effects": eff}
    check(cr.game_keys(g)["full"][0].startswith("play|"), "V8: a control game on the draw consults the gauntlet "
                                                         "on the play")
    t = {"games": [{"gi": i, "otp": (8100001 + i) % 2 == 0, "k": 5} for i in range(40)]}
    play = cr.opposite_seeds(t, "play")
    check(len(play) == 20 and all(g["otp"] for g in play) and len(cr.opposite_seeds(t, "draw")) == 20,
          "pairing: 40 seeds give 20 per parity")


def test_ee_mapping():
    lines = [L(3, "Parallax Wave", 10, "enter"), L(3, "Parallax Wave", 10, "activate", "self"),
             L(4, "Opalescence", 20, "enter"), L(5, "Force of Vigor", 30, "resolve", "opp"),
             L(5, "Enchanted Evening", 40, "enter"), L(6, "Calming Verse", 50, "resolve", "opp")]
    eff, cen = effects(lines, 0, 9)
    want = [(3, 4, "removal", "wave:4"),
            (4, 5, "lock_piece", "exile:5-15:creature:loop:at=start+combat:via=wave"),
            (5, 6, "land_destruction", "zero_toughness:6-15:land"),
            (5, 6, "removal", "destroy:6:artifact:big;destroy:6:enchantment:big"),
            (6, 7, "sweeper", "destroy:7:perm:all")]
    check(specs(eff) == want, "EE: Wave r3 (own fade counters), Wave+Opal loop r4, EE+Opal land lock r5, FoV before EE, "
                              "Calming Verse under EE = full wipe", specs(eff))
    check(cen["activate"] == 1 and cen["events"] == 6, "EE: activations are census only")
    # FoV after EE entered: two lands; Calming Verse without EE: enchantments only
    eff, _ = effects([L(4, "Enchanted Evening", 40, "enter"), L(5, "Force of Vigor", 30, "resolve", "opp"),
                      L(6, "Calming Verse", 50, "resolve", "opp")], 1, 9)
    check([e["spec"] for e in eff][:1] == ["destroy:5:land:0;destroy:5:land:0"]
          and eff[0]["kind"] == "land_destruction", "FoV under EE: up to two lands", specs(eff))
    eff, _ = effects([L(6, "Calming Verse", 50, "resolve", "opp")], 1, 9)
    check(specs(eff) == [(6, 6, "sweeper", "destroy:6:enchantment:all")], "Calming Verse without EE: enchantments")
    # self-target drop
    eff, cen = effects([L(5, "Force of Vigor", 30, "resolve", "self")], 1, 9)
    check(eff == [] and cen["self_ignored"] == 1, "target=self is logged and ignored")
    # T_k >= W drop
    eff, cen = effects([L(3, "Parallax Wave", 10, "enter"), L(6, "Calming Verse", 50, "resolve", "opp")], 1, 6)
    check([e["round"] for e in eff] == [3] and cen["dropped_at_or_after_w"] == 1, "T_k >= W dropped (W = 6)")
    eff, _ = effects([L(6, "Calming Verse", 50, "resolve", "opp")], 1, None)
    check(len(eff) == 1, "an unwon game (W = 16) keeps every effect")
    # Wave leaving early (a real leave) -> its exiles return then
    eff, _ = effects([L(3, "Parallax Wave", 10, "enter"), L(4, "Parallax Wave", 10, "leave")], 1, 9)
    check(specs(eff) == [(3, 3, "removal", "wave:3:ret=4")], "Wave leaving at r4: ret 4")
    # O-Ring: returns when it leaves, never otherwise
    eff, _ = effects([L(3, "Oblivion Ring", 60, "enter"), L(5, "Oblivion Ring", 60, "leave")], 0, 9)
    check(specs(eff) == [(3, 4, "removal", "exile_until:4:nonland:big:ret=6")], "O-Ring leaving r5 on the draw: "
                                                                                "ret 6", specs(eff))
    eff, _ = effects([L(3, "Oblivion Ring", 60, "enter")], 1, 9)
    check(specs(eff) == [(3, 3, "removal", "exile_until:3:nonland:big:ret=%d" % cr.NEVER)], "O-Ring kept: no return")
    # the Wave entering with Opalescence already out: the loop subsumes the exile-until
    eff, _ = effects([L(3, "Opalescence", 20, "enter"), L(4, "Parallax Wave", 10, "enter")], 1, 9)
    check(specs(eff) == [(4, 4, "lock_piece", "exile:4-15:creature:loop:at=start+combat")], "Wave under Opal: loop only", specs(eff))
    # the loop broken when Opalescence leaves (on the play: through the gauntlet's turn 5)
    eff, _ = effects([L(3, "Opalescence", 20, "enter"), L(4, "Parallax Wave", 10, "enter"),
                      L(6, "Opalescence", 20, "leave")], 1, 9)
    check(specs(eff) == [(4, 4, "lock_piece", "exile:4-5:creature:loop:at=start+combat")], "loop ends when Opal leaves", specs(eff))
    # the Wave's self-exile loop (leave + enter in one round) is ONE interval
    eff, _ = effects([L(3, "Opalescence", 20, "enter"), L(4, "Parallax Wave", 10, "enter"),
                      L(5, "Parallax Wave", 10, "leave"), L(5, "Parallax Wave", 10, "enter")], 1, 9)
    check(specs(eff) == [(4, 4, "lock_piece", "exile:4-15:creature:loop:at=start+combat")], "same-round leave/enter: continuous")
    # a second, FRESH Wave entering as the loop starts: the loop runs through it, not the replay's older Wave
    eff, _ = effects([L(3, "Parallax Wave", 10, "enter"), L(4, "Opalescence", 20, "enter"),
                      L(4, "Parallax Wave", 11, "enter")], 1, 9)
    check(specs(eff) == [(3, 3, "removal", "wave:3"), (4, 4, "lock_piece", "exile:4-15:creature:loop:at=start+combat")],
          "fresh Wave at the loop's start: the loop is not coupled to the older Wave", specs(eff))
    # Sterling Grove: at most one of ours, else the Wave is shrouded and the loop is impossible
    base = [L(3, "Opalescence", 20, "enter"), L(4, "Parallax Wave", 10, "enter"), L(2, "Sterling Grove", 70, "enter")]
    eff, _ = effects(base, 1, 9)
    check([e["kind"] for e in eff] == ["lock_piece"], "one Grove: loop allowed")
    eff, _ = effects(base + [L(4, "Sterling Grove", 71, "enter")], 1, 9)
    check([e["kind"] for e in eff] == ["removal"], "two Groves: no loop, the Wave alone", specs(eff))
    # the engine closes every open interval at game end (why:game_end): not a real leave
    eff, cen = effects([L(3, "Parallax Wave", 10, "enter"), L(4, "Opalescence", 20, "enter"),
                        L(8, "Parallax Wave", 10, "leave", detail="ctrl:own,why:game_end"),
                        L(8, "Opalescence", 20, "leave", detail="ctrl:own,why:game_end")], 1, 8)
    check(specs(eff) == [(3, 3, "removal", "wave:3"),
                         (4, 4, "lock_piece", "exile:4-15:creature:loop:at=start+combat:via=wave")] and cen["game_end"] == 2,
          "game_end leaves keep the intervals open (Wave on its own counters, loop to 15)", specs(eff))
    # a listed permanent the passive opponent controls is not ours (no role, no effect)
    eff, cen = effects([L(3, "Opalescence", 20, "enter"),
                        L(4, "Parallax Wave", 11, "enter", detail="ctrl:opp")], 1, 9)
    check(eff == [] and cen["opp_permanent"] == 1, "ctrl:opp permanent ignored", specs(eff))
    # rounds stay non-decreasing (control_score's requirement)
    eff, _ = effects([L(5, "Calming Verse", 50, "resolve", "opp"), L(3, "Parallax Wave", 10, "enter")], 1, 9)
    check([e["round"] for e in eff] == [3, 5], "effects sorted by round")


def test_bodies():
    """Design 5.6.1 steps 2 and 5: Opalescence-animated enchantments as `body` effects; the blocking stamp."""
    lines = [L(2, "Enchantress's Presence", 80, "enter"), L(2, "Utopia Sprawl", 90, "enter"),
             L(3, "Opalescence", 20, "enter"), L(4, "Oblivion Ring", 60, "enter"), L(5, "Sterling Grove", 70, "enter"),
             L(7, "Opalescence", 20, "leave")]
    evs = cr.parse_sched(lines)
    lst = evs[next(iter(evs))]
    eff, _ = cr.build_effects(lst, 1, 9, INFO, False, True, "none")
    bodies = sorted(e["spec"] for e in eff if e["kind"] == "blocker")
    want = sorted(["body:3-4:3/3:name=Enchantress's Presence", "body:5-6:3/3:hexproof:name=Enchantress's Presence",
                   "body:4-4:3/3:name=Oblivion Ring", "body:5-6:3/3:hexproof:name=Oblivion Ring",
                   "body:5-6:2/2:name=Sterling Grove"])
    check(bodies == want, "bodies: every other non-Aura enchantment under Opalescence is an MV/MV body; Grove's shroud "
                          "(hexproof) splits a run; no Aura, no body for Opalescence itself", bodies)
    check(all(e["source"] == "deck:opal_body" for e in eff if e["kind"] == "blocker"), "bodies: source deck:opal_body")
    rounds = [e["round"] for e in eff]
    check(rounds == sorted(rounds), "bodies: effects stay sorted by round")
    eff0, _ = cr.build_effects(lst, 1, 9, INFO, False)
    check(not [e for e in eff0 if e["kind"] == "blocker"], "bodies: off by default (the key does not change)")
    eff1, _ = cr.build_effects(lst, 0, 9, INFO, False, True, "none")
    check("body:4-5:3/3:name=Enchantress's Presence" in [e["spec"] for e in eff1],
          "bodies: on the draw the injection turn is round + 1", specs(eff1))
    lc = cr.log_cards(INFO)
    check("blocker" in lc.get("Enchantress's Presence", []) and "Utopia Sprawl" not in lc
          and "blocker" in lc.get("Exploration", []), "log_cards: every non-Aura enchantment is logged under Opalescence",
          {k: v for k, v in lc.items() if "blocker" in v})
    check(cr.mana_value("{3}{W/U}{W/U}") == 5 and cr.mana_value("{X}{G}") == 1, "mana_value: hybrid 1, X 0")
    # step 5: the blocking job fields are in every cell stamp and job, and absent (old stamp ids) when off
    t = table("burn", [5] * 40)
    sid_off = cr.stamp_id(cr.cell_stamp(t))
    cr.BLOCK.update({"ctrl_block": "rule", "ctrl_attack": "hold"})
    try:
        st = cr.cell_stamp(t)
        jobs, meta = cr.build_manifest({"burn": [("play|body:3-5:4/4", 1, 15)]}, {"burn": t},
                                       {"burn": {"deck": "d", "profile": "p"}}, {})
        check(st.get("ctrl_block") == "rule" and st.get("ctrl_attack") == "hold" and cr.stamp_id(st) != sid_off,
              "stamp: blocking is part of the cell stamp")
        check(jobs[0].get("ctrl_block") == "rule" and jobs[0].get("ctrl_attack") == "hold"
              and meta[jobs[0]["name"]]["stamp"] == st, "manifest: blocking job fields", jobs[0])
    finally:
        cr.BLOCK.clear()
    check(cr.stamp_id(cr.cell_stamp(t)) == sid_off and "ctrl_block" not in cr.cell_stamp(t),
          "stamp: unchanged when blocking is off")


def flat(effs):
    """A schedule's parts in order: [(round, inject, kind, spec)]."""
    return [(e["round"], e["inject"], p["kind"], p["spec"]) for e in effs for p in cr.effect_parts(e)]


def all_rows(effs):
    """{row: schedule} for the full schedule and every "without kind X" row (part-aware)."""
    out = {"full": effs}
    for k in cr.schedule_kinds(effs):
        out["-" + k] = cr.drop_kind(effs, k)
    return out


def e_of(effs, w, oracle, form):
    """E(g) of one pair: the prefix delays from an oracle on the cell KEY (so identical keys give identical cells)."""
    keys = cr.prefix_keys("play", effs)
    return cs.pair_score(w, [e["round"] for e in effs], [oracle(k) for k in keys], form)


def test_body_merge():
    """v2 body merges (logs/control-mode/v2-prep.md "Body merges"): a synthetic case per merge."""
    # Round 4: Opalescence enters beside a Wave (r3), Enchanted Evening (r3), Presence (r2) and Sterling Grove (r3):
    # the loop, the land lock and four bodies all start on round 4. Round 6: Exploration and an Oblivion Ring enter
    # under Opalescence: two bodies plus the O-Ring's own exile (an EVENT effect, never merged).
    lines = [L(2, "Enchantress's Presence", 80, "enter"), L(3, "Parallax Wave", 10, "enter"),
             L(3, "Enchanted Evening", 40, "enter"), L(3, "Sterling Grove", 70, "enter"),
             L(4, "Opalescence", 20, "enter"), L(6, "Exploration", 85, "enter"), L(6, "Oblivion Ring", 60, "enter")]
    evs = cr.parse_sched(lines)
    lst = evs[next(iter(evs))]
    un, _ = cr.build_effects(lst, 1, 9, INFO, False, True, "none")
    mb, _ = cr.build_effects(lst, 1, 9, INFO, False, True, "bodies")
    ma, _ = cr.build_effects(lst, 1, 9, INFO, False, True, "animating")
    dflt, _ = cr.build_effects(lst, 1, 9, INFO, False, True)
    nb = sum(1 for e in un if e["kind"] == "blocker")
    check(nb == 6 and len(un) == 10, "merge fixture: 6 bodies (4 on r4, 2 on r6), the loop, the land lock, the "
                                     "Wave's own effect and the O-Ring exile", specs(un))
    check(flat(mb) == flat(un) and flat(ma) == flat(un), "merge: every part kept, in the original order (both modes)",
          (flat(mb), flat(ma)))
    check(flat(dflt) == flat(ma) and cr.DEFAULT_BODY_MERGE == "animating", "merge: the default is `animating`")
    # bodies: one effect per round's bodies; the deck-rule effects stay separate
    r4 = [e for e in mb if e["round"] == 4]
    check([cr.effect_kinds(e) for e in r4] == [["lock_piece"], ["land_destruction"], ["blocker"]]
          and len(r4[2]["parts"]) == 4 and r4[2]["kind"] == "blocker",
          "merge `bodies`: the four r4 bodies are ONE effect after the loop and the land lock", specs(r4))
    r6 = [e for e in mb if e["round"] == 6]
    check([cr.effect_kinds(e) for e in r6] == [["blocker"], ["removal"]] and len(r6[0]["parts"]) == 2,
          "merge `bodies`: the r6 bodies are one effect; the O-Ring exile (an event) stays its own", specs(r6))
    # animating: the loop, the land lock and the r4 bodies are one effect; r6 has no deck-rule effect
    a4 = [e for e in ma if e["round"] == 4]
    check(len(a4) == 1 and a4[0]["kinds"] == ["lock_piece", "land_destruction", "blocker"]
          and a4[0]["kind"] == "lock_piece" and len(a4[0]["parts"]) == 6,
          "merge `animating`: loop + land lock + 4 bodies are ONE r4 effect (kinds kept per part)", specs(a4))
    check([e["spec"] for e in ma if e["round"] == 6] == [e["spec"] for e in r6],
          "merge `animating`: a round without a deck-rule effect merges its bodies only")
    # keys: the merged schedules' keys are a SUBSET of the unmerged ones (same cells), for every row
    for lab, m in (("bodies", mb), ("animating", ma)):
        rows_u, rows_m = all_rows(un), all_rows(m)
        check(set(rows_m) == set(rows_u), "merge %s: the same 'without kind X' rows" % lab, (sorted(rows_m),
                                                                                           sorted(rows_u)))
        ok_sub = all(set(cr.prefix_keys("play", rows_m[r])) <= set(cr.prefix_keys("play", rows_u[r])) for r in rows_u)
        ok_last = all(cr.prefix_keys("play", rows_m[r])[-1:] == cr.prefix_keys("play", rows_u[r])[-1:]
                      for r in rows_u)
        check(ok_sub and ok_last, "merge %s: every row's keys are a subset of the unmerged row's keys, ending on the "
                                  "same full-schedule key" % lab)
        # "without kind X" removes exactly what it removed before: the same parts, in the same order
        check(all(flat(rows_m[r]) == flat(rows_u[r]) for r in rows_u),
              "merge %s: every 'without kind X' row removes exactly the parts it removed unmerged" % lab,
              {r: (flat(rows_m[r]), flat(rows_u[r])) for r in rows_u if flat(rows_m[r]) != flat(rows_u[r])})
        gk = cr.game_keys({"otp": True, "effects": m})
        gu = cr.game_keys({"otp": True, "effects": un})
        nk_m = len(set(gk["full"]) | {k for v in gk["without"].values() for k in v})
        nk_u = len(set(gu["full"]) | {k for v in gu["without"].values() for k in v})
        check(nk_m < nk_u, "merge %s: fewer distinct keys (%d < %d)" % (lab, nk_m, nk_u))
    # kind-aware drops in `animating`: -lock_piece keeps the land lock and the bodies (as one effect); -blocker keeps
    # the loop and the land lock (as one effect); -land_destruction keeps the loop and the bodies
    def kinds_of_r4(effs):
        return [cr.effect_kinds(e) for e in effs if e["round"] == 4]
    check(kinds_of_r4(cr.drop_kind(ma, "lock_piece")) == [["land_destruction", "blocker"]]
          and kinds_of_r4(cr.drop_kind(ma, "blocker")) == [["lock_piece", "land_destruction"]]
          and kinds_of_r4(cr.drop_kind(ma, "land_destruction")) == [["lock_piece", "blocker"]],
          "merge `animating`: 'without X' drops only the X parts of the merged effect")
    one = cr.drop_kind(cr.drop_kind(ma, "lock_piece"), "blocker")
    check([e for e in one if e["round"] == 4] == [e for e in un if e["round"] == 4 and e["kind"] == "land_destruction"],
          "drop_kind: a merged effect left with ONE part is exactly the unmerged effect (same fields, same key)")
    # the Wave policy arms reach a Wave part inside a merged effect; the merged spec follows its parts
    wave_m = [dict(e) for e in ma]
    wave_m[0] = cr.combine_parts(wave_m[0]["round"], wave_m[0]["inject"],
                                 [dict(e, spec="wave:%d" % e["inject"], kind="removal", source="enter:wave")
                                  for e in [wave_m[0]]] + list(cr.effect_parts(wave_m[1])))
    arm = cr.arm_effects(wave_m, "reserve2/-")
    check(arm[0]["spec"].split(";")[0].endswith(":policy=reserve2")
          and arm[0]["spec"] == ";".join(p["spec"] for p in arm[0]["parts"]),
          "arm_effects: a Wave part inside a merged effect gets the policy; the joined spec follows the parts",
          arm[0]["spec"])
    check(cr.merge_bodies(cr.build_effects(cr.parse_sched([L(3, "Parallax Wave", 10, "enter"),
                                                           L(4, "Opalescence", 20, "enter")])[("ee__ctrl", 1)],
                                           1, 9, INFO)[0]) == cr.build_effects(
              cr.parse_sched([L(3, "Parallax Wave", 10, "enter"), L(4, "Opalescence", 20, "enter")])[("ee__ctrl", 1)],
              1, 9, INFO)[0], "merge: a schedule without bodies is unchanged")
    try:
        cr.merge_bodies(un, "everything")
        check(False, "merge_bodies: an unknown mode is refused")
    except ValueError:
        check(True, "merge_bodies: an unknown mode is refused")

    # SCORE: with a cell oracle that is monotone within a round (each extra same-round part delays at least as
    # much), E is unchanged by either merge, in both forms and in every row.
    def mono(key):
        parts = cr.key_spec(key).split(";")
        return 0.7 * len(parts) + 0.3 * sum(1 for x in parts if x.startswith("body:"))
    for lab, m in (("bodies", mb), ("animating", ma)):
        same = True
        for form in ("prefix", "chain"):
            for r, effs in all_rows(m).items():
                eu = e_of(all_rows(un)[r], 9, mono, form)
                em = e_of(effs, 9, mono, form)
                same = same and abs(eu - em) < EPS
        check(same, "merge %s: E unchanged (prefix and chain, full and every 'without' row) when the cells are "
                    "monotone within a round" % lab)
    # ... and with a NON-monotone oracle (an intermediate same-round prefix, a state neither game had, delays MORE
    # than the round's full set) the merge removes exactly that fictional term: prefix E can only rise.
    full_u = cr.prefix_keys("play", un)
    mid = full_u[3]                     # loop + land lock + 1 of the 4 r4 bodies: fictional

    def bump(key):
        return 8.0 if key == mid else mono(key)
    eu, ea = e_of(un, 13, bump, "prefix"), e_of(ma, 13, bump, "prefix")
    check(ea > eu + EPS and abs(ea - e_of(ma, 13, mono, "prefix")) < EPS
          and abs(e_of(un, 13, mono, "prefix") - ea) < EPS,
          "merge: a non-monotone intermediate prefix credited E unmerged (%.3f); merged it is gone (%.3f)" % (eu, ea))
    # round trip through enumerate -> ingest -> assemble -> score with a merged schedule and its "without" rows
    rnd = random.Random(11)
    ks = {d: [rnd.choice([4, 5, 6, 7, None]) for _ in range(40)] for d in ("a", "b")}
    tables = {d: table(d, ks[d]) for d in ks}

    def oracle(d, key, gi):
        k = ks[d][gi]
        return None if k is None else k + len(cr.key_spec(key).split(";")) // 2
    for lab, m in (("none", un), ("animating", ma)):
        world = Run(tables, oracle)
        S = [sched([{"gi": 0, "seed": 8200001, "otp": True, "w": 9, "effects": m}])]
        world.run(S, cap="none")
        res = world.results(S, cap="none")
        rep = cs.score_report(res, 12, "chain")
        if lab == "none":
            base = rep
        world.close()
    check(abs(rep["E"] - base["E"]) < EPS and set(rep["e_without"]) == set(base["e_without"])
          and all(abs(rep["e_without"][k] - base["e_without"][k]) < EPS for k in base["e_without"]),
          "merge round trip: assemble + score of the merged schedule equals the unmerged one (monotone oracle), "
          "every 'without' row included", (rep["E"], base["E"], rep["e_without"], base["e_without"]))


def test_subsamples():
    """v2 subsample options: a fixed games subset (by gi) and fewer gauntlet seeds; se-cost on per-pair values."""
    games = [sgame(gi, gi % 2 == 1, 7 + gi % 3, [(3, "removal", "destroy:3:creature:big")]) for gi in range(40)]
    S = sched(games)
    sub = cr.make_games_subset(S, 10, 5)
    otp = [g["otp"] for g in games if g["gi"] in set(sub)]
    check(len(sub) == 10 and sub == sorted(sub) and sum(otp) == 5 and cr.make_games_subset(S, 10, 5) == sub,
          "games subset: fixed (seeded), sorted, stratified by parity in proportion (5 + 5)", sub)
    check(cr.read_games_subset("3,1,3") == [1, 3] and cr.read_games_subset("") is None, "games subset: comma list")
    tmp = tempfile.mkdtemp(prefix="crsub_")
    try:
        f = os.path.join(tmp, "s.json")
        with open(f, "w") as fh:
            json.dump({"format": cr.SUBSET_FORMAT, "gis": [4, 2]}, fh)
        check(cr.read_games_subset(f) == [2, 4], "games subset: JSON file {gis}")
    finally:
        shutil.rmtree(tmp)
    sub_s = cr.apply_games_subset([S], sub)[0]
    check([g["gi"] for g in sub_s["games"]] == sub and len(S["games"]) == 40, "apply_games_subset: filters a copy")
    try:
        cr.apply_games_subset([S], [999])
        check(False, "apply_games_subset: an unknown gi is refused")
    except SystemExit:
        check(True, "apply_games_subset: an unknown gi is refused")
    for bad in (0, 3, 42):
        try:
            cr.check_gauntlet_seeds(bad)
            check(False, "gauntlet seeds %d refused" % bad)
        except SystemExit:
            pass
    check(cr.check_gauntlet_seeds(20) == 20, "gauntlet seeds: even 2..40 accepted, others refused")
    # fewer gauntlet seeds: the first N gis, N/2 of each parity, every deck the same count
    ks = {d: [5] * 40 for d in ("a", "b")}
    tables = {d: table(d, ks[d]) for d in ks}
    _i, c40, _c, _b = cr.enumerate_cells([S], tables, False, "none", tempfile.gettempdir() + "/crsub_none", n=40)
    _i, c20, _c, _b = cr.enumerate_cells([S], tables, False, "none", tempfile.gettempdir() + "/crsub_none", n=20)
    check(all(len(c20[d]) * 2 == len(c40[d]) and all(gi < 20 for _k, gi, _cap in c20[d]) for d in ks),
          "gauntlet seeds 20: half the cells, gi < 20 only", {d: (len(c20[d]), len(c40[d])) for d in ks})
    # round trip with both subsamples: per deck 10 seeds (5 per parity... the opposite parity: 10), subset games only
    world = Run(tables, lambda d, key, gi: 6 + gi % 3)
    world.run([sub_s], cap="none")
    res = cr.assemble([sub_s], tables, 12, True, "none", world.dir, n=20)
    world.close()
    check(len(res["games"]) == 10 and all(len(recs) == 10 for g in res["games"] for recs in g["gauntlet"].values())
          and res["census"]["gauntlet_seeds"] == 20 and res["census"]["games_subset"] == sub,
          "assemble: the subset's games x 10 opposite-parity seeds per deck, recorded in the census")
    # subsample_results / se_cost on synthetic per-pair values
    fill = _fill(tables, S)
    try:
        full = cr.assemble([S], tables, 12, True, "none", fill, n=40)
    finally:
        shutil.rmtree(fill)
    rows = cr.se_cost(full, 12, "prefix", [("all", None, 40), ("sub", sub, 40), ("all20", None, 20)], reps=20, seed=3)
    es = [cs.score_game(g, 12, "prefix")["e"] for g in full["games"]]
    m, se, _ = cr.cg.mean_se(es)
    check(abs(rows[0]["E"] - m) < EPS and abs(rows[0]["se_games"] - se) < EPS and rows[0]["diff_from_first"] == 0
          and rows[1]["games"] == 10 and rows[2]["seeds"] == 20 and rows[0]["se_crossed"] is not None
          and "removal" in rows[0]["without_delta"],
          "se_cost: the full design reproduces the report's E and se; subset / seed rows sized right", rows[:1])
    r20 = cr.subsample_results(full, sub, 20)
    check(len(r20["games"]) == 10 and all(r["gi"] < 20 for g in r20["games"] for recs in g["gauntlet"].values()
                                          for r in recs), "subsample_results: games and seeds cut")


def _fill(tables, S):
    """A temp mapping dir with every cell of S measured (oracle 6 + gi % 3 + effects) -> its path."""
    world = Run(tables, lambda d, key, gi: 6 + gi % 4 + len(cr.key_spec(key).split(";")))
    world.run([S], cap="none")
    return world.dir


def test_keys():
    eff, _ = effects([L(3, "Parallax Wave", 10, "enter"), L(4, "Opalescence", 20, "enter")], 0, 9)
    g = {"otp": 0, "w": 9, "effects": eff}
    ks = cr.game_keys(g)
    LOOP = "exile:5-15:creature:loop:at=start+combat:via=wave"
    R2 = "wave:4:policy=reserve2"
    # "full" / "without" are the HEADLINE arm's (reserve2, USER S9 11-29)
    check(ks["full"] == ["play|" + R2, "play|" + R2 + ";" + LOOP], "prefix keys (headline arm reserve2)", ks["full"])
    check(ks["without"] == {"lock_piece": ["play|" + R2], "removal": ["play|" + LOOP]}, "without-kind keys",
          ks["without"])
    # S9 policy arms: one per Wave policy, headline first; greedy (the engine default) is the plain spec
    check(list(ks["arms"]) == ["%s/-" % p for p in cr.WAVE_POLICIES] and cr.WAVE_POLICIES[0] == "reserve2",
          "a Wave-alone game expands into one arm per policy, reserve2 first", list(ks["arms"]))
    check(ks["arms"]["greedy/-"]["full"] == ["play|wave:4", "play|wave:4;" + LOOP]
          and ks["arms"]["reserve1/-"]["full"] == ["play|wave:4:policy=reserve1", "play|wave:4:policy=reserve1;" + LOOP]
          and ks["arms"]["reserve1/-"]["without"]["removal"] == ["play|" + LOOP], "a policy arm's keys", ks["arms"])
    infos = cr.key_infos([{"games": [g]}])
    k2 = ks["full"][1]
    check(infos[k2]["parent"] == ks["full"][0] and infos[k2]["inject_first"] == 4 and infos[k2]["inject_last"] == 5
          and infos[k2]["t_first"] == 3 and infos[k2]["maxw"] == 9, "key info: parent, inject turns, maxw", infos[k2])
    check(infos["play|" + LOOP]["t_first"] == 4, "a without-key's first effect is its own")
    check("play|wave:4:policy=biggest" in infos and len(infos) == 2 + 3 * 2 + 1,
          "key_infos notes every arm (plan counts their cells)", sorted(infos))
    g0 = {"otp": 0, "w": 9, "effects": effects([L(4, "Opalescence", 20, "enter")], 0, 9)[0]}
    check(list(cr.game_keys(g0)["arms"]) == ["-/-"], "no Wave alone, no FoV under EE: one arm")

    # S12 (USER 11-29): Force of Vigor under EE -> three target arms; without EE no arm
    effv, _ = effects([L(4, "Enchanted Evening", 40, "enter"), L(5, "Force of Vigor", 30, "resolve", "opp")], 0, 9)
    gv = {"otp": 0, "w": 9, "effects": effv}
    kv = cr.game_keys(gv)
    check(list(kv["arms"]) == ["-/lands", "-/creatures", "-/nonland"], "FoV under EE: three target arms",
          list(kv["arms"]))
    check(kv["arms"]["-/lands"]["full"] == ["play|destroy:6:land:0;destroy:6:land:0"]
          and kv["arms"]["-/creatures"]["full"] == ["play|destroy:6:creature:big;destroy:6:creature:big"]
          and kv["arms"]["-/nonland"]["full"] == ["play|destroy:6:nonland:big;destroy:6:nonland:big"],
          "FoV arms' specs (lands = the pre-11-29 spec, so its cells are reused)", kv["arms"])
    effn, _ = effects([L(5, "Force of Vigor", 30, "resolve", "opp")], 0, 9)
    check(list(cr.game_keys({"otp": 0, "w": 9, "effects": effn})["arms"]) == ["-/-"],
          "FoV without EE: artifact + enchantment, no arm")
    # a Wave game with FoV under EE: the product (4 x 3)
    effw, _ = effects([L(3, "Parallax Wave", 10, "enter"), L(4, "Enchanted Evening", 40, "enter"),
                       L(5, "Force of Vigor", 30, "resolve", "opp")], 0, 9)
    kw = cr.game_keys({"otp": 0, "w": 9, "effects": effw})
    check(len(kw["arms"]) == 12 and list(kw["arms"])[0] == "reserve2/lands", "Wave x FoV arms: the product",
          list(kw["arms"]))
    check(cr.project_arm("greedy/creatures", {"greedy/-": 1, "reserve2/-": 1}) == "greedy/-"
          and cr.project_arm("greedy/creatures", {"-/creatures": 1}) == "-/creatures"
          and cr.project_arm("greedy/creatures", {"-/-": 1}) == "-/-", "project_arm onto a game's own arms")

    # best_arm / per-pair reading: the latest kill (None = unkilled = the largest delay); ties go to the first arm
    by = {"reserve2/-": {"D": [{"gi": 0, "k": 5, "prefix_k": [6, None]}, {"gi": 1, "k": 5, "prefix_k": [5]}]},
          "greedy/-": {"D": [{"gi": 0, "k": 5, "prefix_k": [6, 7]}, {"gi": 1, "k": 5, "prefix_k": [6]}]},
          "reserve1/-": {"D": [{"gi": 0, "k": 5, "prefix_k": [6, 9]}, {"gi": 1, "k": 5, "prefix_k": [6]}]},
          "biggest/-": {"D": [{"gi": 0, "k": 5, "prefix_k": [6, 8]}, {"gi": 1, "k": 5, "prefix_k": [6]}]}}
    b = cr.best_arm(by)["D"]
    check(b[0]["arm"] == "reserve2/-" and b[0]["prefix_k"] == [6, None] and b[1]["arm"] == "greedy/-"
          and b[0]["arms"]["greedy/-"] == [6, 7], "best arm: the latest kill; ties go to the first", b)
    # select_arms: the four readings
    m = cr.merge_arms(by)
    res = {"horizon": 12, "games": [{"game": 0, "w": 9, "on_the_play": True,
                                     "effects": [{"round": 3, "kind": "removal"}, {"round": 4, "kind": "lock_piece"}],
                                     "gauntlet": {"D": [m["D"][0]]}, "without": {}},
                                    {"game": 1, "w": 9, "on_the_play": True,
                                     "effects": [{"round": 3, "kind": "removal"}],
                                     "gauntlet": {"D": [m["D"][1]]}, "without": {}}]}
    head = cr.default_arm(res)
    check(head["games"][0]["gauntlet"]["D"][0]["prefix_k"] == [6, None]
          and head["games"][1]["gauntlet"]["D"][0]["prefix_k"] == [5], "headline: reserve2 on every pair")
    gr, ch = cr.select_arms(res, "greedy", "matchup")
    check(gr["games"][0]["gauntlet"]["D"][0]["prefix_k"] == [6, 7] and ch["full"]["D"] == "greedy/lands",
          "fixed greedy reading", ch)
    pp, _ = cr.select_arms(res, None, "pair")
    check(pp["games"][0]["gauntlet"]["D"][0]["arm"] == "reserve2/-"
          and pp["games"][1]["gauntlet"]["D"][0]["arm"] == "greedy/-", "per-pair reading: each pair its own arm")
    mm, ch = cr.select_arms(res, None, "matchup")
    arms_used = {g["gauntlet"]["D"][0]["arm"] for g in mm["games"]}
    check(len(arms_used) == 1, "per-matchup reading: ONE policy per gauntlet deck", (arms_used, ch))
    # the matchup choice minimises the deck's mean pair score over the candidates
    tot = {}
    for c in cr.candidate_arms(None):
        ssum = 0.0
        for g in res["games"]:
            r = g["gauntlet"]["D"][0]
            pk = r["arms"][cr.project_arm(c, r["arms"])]
            ssum += cs.pair_score(9, [e["round"] for e in g["effects"]], [cs.delay(5, x) for x in pk], "prefix")
        tot[c] = ssum
    best = min(cr.candidate_arms(None), key=lambda c: (tot[c], cr.candidate_arms(None).index(c)))
    check(ch["full"]["D"] == best, "per-matchup choice = the lowest mean pair score", (ch, tot))
    rd = cr.arm_readings(res, 12)
    check(rd["c_pair"]["E"] <= rd["b_matchup"]["E"] + 1e-12 <= rd["a_reserve2"]["E"] + 2e-12
          and rd["b_matchup"]["E"] <= rd["d_greedy"]["E"] + 1e-12,
          "readings: per pair <= per matchup <= any fixed policy", {k: v["E"] for k, v in rd.items()})


def table(deck, ks, seed_base=8100001, depth=5, budget=20, src="T" * 40):
    return {"format": "ctrl-baseline-v1", "deck": deck,
            "stamp": {"decklist_sha256": "d", "artifacts": {}, "src_tree": src, "src_dirty": False,
                      "harness": "ctrl-inject-v1", "seed_base": seed_base, "n": len(ks), "max_turns": 15,
                      "depth": depth, "budget_ms": budget},
            "cpu_ms": 100 * len(ks),
            "games": [{"gi": i, "seed": seed_base + i, "otp": (seed_base + i) % 2 == 0, "k": k, "digest": "x%d" % i}
                      for i, k in enumerate(ks)]}


def sched(games):
    return {"format": cr.SCHED_FORMAT, "deck": "Ctrl", "census": {}, "games": games}


def sgame(gi, otp, w, effs):
    out = []
    for t, kind, spec in effs:
        out.append({"round": t, "inject": cr.inject_turn(t, otp), "kind": kind, "card": "c", "spec": spec})
    return {"gi": gi, "seed": 8200001 + gi, "otp": otp, "w": w, "effects": out}


def test_cells():
    infos = {"play|a": {"inject_first": 4, "inject_last": 4, "t_first": 3, "t_last": 3, "maxw": 9, "parent": None},
             "play|a;b": {"inject_first": 4, "inject_last": 7, "t_first": 3, "t_last": 6, "maxw": 9,
                          "parent": "play|a"}}
    sid = "S"
    st, v, cap = cr.classify_cell("play|a", infos["play|a"], {"gi": 0, "k": 3}, {}, sid, infos)
    check(st == "screened" and v == 3, "rule 1: the gauntlet killed on round 3, before the round-4 injection")
    st, _, _ = cr.classify_cell("play|a", infos["play|a"], {"gi": 0, "k": 4}, {}, sid, infos)
    check(st == "needed", "rule 1: a kill ON the injection round is still replayed")
    st, _, _ = cr.classify_cell("play|a", infos["play|a"], {"gi": 0, "k": None}, {}, sid, infos)
    check(st == "base_unwon", "S2: an undisrupted game with no kill by 15 is not replayed (D = 0)")
    check(cr.cell_cap(5, infos["play|a;b"], "chain") == 11 and cr.cell_cap(5, infos["play|a;b"], "prefix") == 8
          and cr.cell_cap(9, infos["play|a"]) == 15, "early-stop cap: K + W - T_1 (chain-safe), K + W - T_k, <= 15")
    cache = {(sid, "play|a", 0): {"k_ctrl": None, "censor_at": 10}}
    st, _, cap = cr.classify_cell("play|a", infos["play|a"], {"gi": 0, "k": 5}, cache, sid, infos, "chain")
    check(st == "needed" and cap == 11, "cache: an unwon cell at cap 10 does not serve a consumer needing 11")
    cache = {(sid, "play|a", 0): {"k_ctrl": None, "censor_at": 11}}
    st, v, _ = cr.classify_cell("play|a", infos["play|a"], {"gi": 0, "k": 5}, cache, sid, infos, "chain")
    check(st == "cached" and v is None, "cache: an unwon cell at cap 11 is a lock for it")
    # --cap none (the default since 11-29): 15 whatever W; an early-stop cell stored unwon below 15 is re-run at 15
    check(cr.DEFAULT_CAP == "none" and cr.cell_cap(3, infos["play|a;b"]) == 15 and cr.cell_cap(3, infos["play|a"],
                                                                                               "none") == 15,
          "cap none: every cell at max_turns 15 (the default)")
    st, _, cap = cr.classify_cell("play|a", infos["play|a"], {"gi": 0, "k": 5}, cache, sid, infos)
    check(st == "needed" and cap == 15, "cap none: a capped unkilled cell (11) is NEEDED again, at 15")
    st, v, _ = cr.classify_cell("play|a", infos["play|a"], {"gi": 0, "k": 5},
                                {(sid, "play|a", 0): {"k_ctrl": None, "censor_at": 15}}, sid, infos)
    check(st == "cached" and v is None, "cap none: a cell unwon at 15 is a lock for every consumer")
    i2 = dict(infos["play|a"], maxw=16)
    st, v, _ = cr.classify_cell("play|a", i2, {"gi": 0, "k": 5}, {(sid, "play|a", 0): {"k_ctrl": 9, "censor_at": 15}},
                                sid, {"play|a": i2})
    check(st == "cached" and v == 9, "cap none: the cell serves a consumer with any W (W is not in the key or cap)")
    cache = {(sid, "play|a", 0): {"k_ctrl": 6, "censor_at": 8}}
    st, v, _ = cr.classify_cell("play|a", infos["play|a"], {"gi": 0, "k": 5}, cache, sid, infos)
    check(st == "cached" and v == 6, "cache: a kill before its cap is kept (also under cap none; V7 samples it)")
    st, v, _ = cr.classify_cell("play|a;b", infos["play|a;b"], {"gi": 0, "k": 5}, cache, sid, infos)
    check(st == "implied" and v == 6, "implied: the parent killed on 6, before the round-7 effect starts")
    st, _, _ = cr.classify_cell("play|a;b", infos["play|a;b"], {"gi": 0, "k": 5},
                                {(sid, "play|a", 0): {"k_ctrl": 7, "censor_at": 15}}, sid, infos)
    check(st == "needed", "implied: a parent kill ON the child's injection round is replayed")
    st, _, _ = cr.classify_cell("play|a", infos["play|a"], {"gi": 0, "k": 5}, cache, "OTHER", infos)
    check(st == "needed", "S8: a cell under another baseline stamp is never used")


def test_manifest():
    t = table("burn", [5] * 40)
    cells = {"burn": [("play|skip:4", 2, 11), ("play|skip:4", 6, 11), ("play|skip:4", 4, 11),
                      ("play|skip:4", 8, 12)]}
    jobs, meta = cr.build_manifest(cells, {"burn": t}, {"burn": {"deck": "decks/Burn/Burn.txt",
                                                                "profile": "decks/Burn/Burn.profile.json"}},
                                   {"burn": (10.0, 1.0, "m")})
    j = [x for x in jobs if x["max_turns"] == 11][0]
    check(j["seed"] == 8100001 + 2 and j["game_index"] == 2 and j["games"] == 5 and j["skip_games"] == [3, 5]
          and j["ctrl_inject"] == "skip:4" and j["budget_ms"] == 20, "manifest: pairing contract (seed = BASE + lo, "
                                                                     "game_index = lo, skip_games = gaps)", j)
    check(len(jobs) == 2 and "depth" not in j, "manifest: one job per (deck, key, cap), no depth key at play")
    jobs, _ = cr.build_manifest(cells, {"burn": t}, {"burn": {"deck": "d", "profile": "p"}}, {}, "d3b10")
    check(all(x["depth"] == 3 and x["budget_ms"] == 10 for x in jobs), "manifest: d3b10 pins depth 3 / budget 10")
    gi_seed = [(gi, j["seed"] - j["game_index"] + gi) for j in jobs for gi in meta[j["name"]]["gis"]]
    check(all(s == 8100001 + gi for gi, s in gi_seed), "manifest: every cell's game plays seed 8100001 + gi")


class Run:
    """A synthetic replay world: fake baselines, a cell oracle, and the real enumerate -> manifest -> ingest ->
    cache -> assemble path in a temp mapping dir."""

    def __init__(self, tables, oracle):
        self.tables, self.oracle = tables, oracle
        self.dir = tempfile.mkdtemp(prefix="crtest_")

    def run(self, schedules, cap="chain", without=True, defer=False):
        infos, cells, counts, _ = cr.enumerate_cells(schedules, self.tables, without, cap, self.dir, defer=defer)
        entries = {d: {"deck": d, "profile": d} for d in self.tables}
        jobs, meta = cr.build_manifest(cells, self.tables, entries, {})
        wins = {}
        for j in jobs:
            m = meta[j["name"]]
            w = {}
            for gi in m["gis"]:
                k = self.oracle(m["deck"], m["key"], gi)
                w[gi] = (k if (k is not None and k <= m["cap"]) else -1, "dg")
            wins[j["name"]] = w
        recs = cr.ingest_records({"jobs": meta}, wins, {})
        for d, rs in recs.items():
            with open(os.path.join(self.dir, d + ".jsonl"), "a") as f:
                for r in rs:
                    f.write(json.dumps(r) + "\n")
        return counts, sum(len(m["gis"]) for m in meta.values())

    def results(self, schedules, cap="chain", without=True):
        return cr.assemble(schedules, self.tables, 12, without, cap, self.dir)

    def close(self):
        shutil.rmtree(self.dir)


def test_round_trip():
    rnd = random.Random(7)
    ks = {d: [rnd.choice([3, 4, 5, 6, 7, None]) for _ in range(40)] for d in ("a", "b")}
    tables = {d: table(d, ks[d]) for d in ks}

    def oracle(d, key, gi):
        k = ks[d][gi]
        n = key_spec_len(key)
        return None if (gi + n) % 5 == 0 else k + n + (gi % 3)
    world = Run(tables, oracle)
    games = [sgame(0, True, 9, [(3, "removal", "destroy:3:creature:big"), (5, "lock_piece", "skip:5-15")]),
             sgame(1, False, 8, [(4, "removal", "destroy:5:creature:big")]),
             sgame(2, True, None, [])]
    S = [sched(games)]
    world.run(S)
    res = world.results(S)
    rep = cs.score_report(res, 12, "prefix")
    # direct computation from the oracle
    es = []
    for g in games:
        w = cs.censor_w(g["w"], 12)
        par = cr.gauntlet_parity(g["otp"])
        rounds = [e["round"] for e in g["effects"]]
        keys = cr.prefix_keys(par, g["effects"])
        per = {}
        for d in ks:
            vals = []
            for gg in cr.opposite_seeds(tables[d], par):
                kb = gg["k"]
                ds = []
                for key in keys:
                    if kb is None:
                        ds.append(0.0)
                    elif g["effects"][0]["inject"] > kb:
                        ds.append(0.0)
                    else:
                        ds.append(cs.delay(kb, oracle(d, key, gg["gi"])))
                vals.append(cs.pair_score(w, rounds, ds))
            per[d] = sum(vals) / len(vals)
        es.append(sum(per.values()) / len(per))
    direct = sum(es) / len(es)
    check(abs(rep["E"] - direct) < 1e-9, "round trip: assemble -> score equals the direct pair-score computation "
                                          "(%.6f vs %.6f)" % (rep["E"], direct))
    check(set(rep["e_without"]) == {"removal", "lock_piece"}, "round trip: 'without kind X' scored from its keys")
    g0 = res["games"][0]
    check(len(g0["gauntlet"]["a"]) == 20 and all(len(r["prefix_k"]) == 2 for r in g0["gauntlet"]["a"]),
          "round trip: 20 opposite-parity seeds per deck, one kill per prefix")
    first = cs.score_report(cr.truncated(res, lambda e: True), 12)["E"]
    nothing = cs.score_report(cr.truncated(res, lambda e: False), 12)["E"]
    check(rep["E"] <= first + EPS and abs(nothing - rep["W"]) < EPS,
          "V12 helper: E(first effect only) >= E(all), E(no effect) == W")
    txt = cr.format_full_report(res, 12)
    check("beside raw W" in txt and "form=chain" in txt and "race win" in txt and "-lock_piece" in txt
          and "unwon share" in txt, "report: E beside W, both forms, race win, without rows, unwon share")
    world.close()


def key_spec_len(key):
    return len(cr.key_spec(key).split(";"))


def test_v1_v3_v4():
    ks = {d: [4 + (i % 4) for i in range(40)] for d in ("a", "b", "c")}
    tables = {d: table(d, ks[d]) for d in ks}
    # V1: empty schedules -> E == W exactly, per game, through assemble + score; no cell needed
    world = Run(tables, lambda d, key, gi: None)
    games = [sgame(i, i % 2 == 0, w, []) for i, w in enumerate([5, 7, None, 12, 13])]
    S = [sched(games)]
    counts, ncells = world.run(S)
    res = world.results(S)
    ok = all(abs(cs.score_game(g, 12)["e"] - cs.censor_w(g["w"], 12)) < EPS for g in res["games"])
    rep = cs.score_report(res, 12)
    check(ok and ncells == 0 and abs(rep["E"] - rep["W"]) < EPS, "V1: empty schedule -> E == W per game, 0 cells")
    world.close()
    # V3: a hand-built skip lock from round L, every replay unwon -> E == L exactly (L < W, all K >= inject)
    Lr = 3
    lock = ";".join("skip:%d" % r for r in range(Lr, 16))
    world = Run(tables, lambda d, key, gi: None)
    games = [sgame(0, True, 9, [(Lr, "lock_piece", lock)]), sgame(1, True, 12, [(Lr, "lock_piece", lock)])]
    S = [sched(games)]
    world.run(S)
    res = world.results(S)
    es = [cs.score_game(g, 12)["e"] for g in res["games"]]
    check(all(abs(e - Lr) < EPS for e in es), "V3: skip:%d;...;skip:15 lock -> E == %d per game" % (Lr, Lr), es)
    check(res["census"]["locks_at_cap"] + res["census"]["locks_at_15"] == res["census"]["measured"],
          "V3: every measured cell is a lock")
    world.close()
    # V4: appending an effect never raises E; the shorter schedule's cells are shared bit-identically
    rnd = random.Random(11)
    for trial in range(30):
        memo = {}

        def oracle(d, key, gi, memo=memo):
            if (d, key, gi) not in memo:
                memo[(d, key, gi)] = rnd.choice([None, ks[d][gi], ks[d][gi] + 1, ks[d][gi] + 3, ks[d][gi] - 1])
            return memo[(d, key, gi)]
        world = Run(tables, oracle)
        otp = trial % 2 == 0
        w = rnd.choice([6, 8, 10, None])
        e1 = [(3, "removal", "destroy:%d:creature:big" % cr.inject_turn(3, otp))]
        e2 = e1 + [(5, "sweeper", "destroy:%d:creature:all" % cr.inject_turn(5, otp))]
        S1, S2 = [sched([sgame(0, otp, w, e1)])], [sched([sgame(0, otp, w, e2)])]
        world.run(S1)
        world.run(S2)
        a = cs.score_report(world.results(S1, without=False), 12)["E"]
        b = cs.score_report(world.results(S2, without=False), 12)["E"]
        if b > a + EPS:
            check(False, "V4: appending an effect raised E (trial %d: %.4f -> %.4f)" % (trial, a, b))
            world.close()
            return
        world.close()
    check(True, "V4: appending an effect never raised E (30 random trials, shared prefix cells)")


def test_defer():
    """Parents first: pass 1 runs no cell a parent may imply; pass 2 finds them implied or needed; the assembled
    results equal a single-pass run's (the implied rule is exact when the game IS the parent's)."""
    ks = {"a": [4 + (i % 3) for i in range(40)]}
    tables = {"a": table("a", ks["a"])}

    def oracle(d, key, gi):
        k = ks[d][gi]
        par = k + 1                                     # effect 1 delays every game one round (kills on 5..7)
        if key_spec_len(key) == 1:
            return par
        return par if par < 7 else par + 2              # effect 2 (injected on 7) acts only if the game lasts
    S = [sched([sgame(0, True, 10, [(3, "removal", "destroy:3:creature:big"), (7, "sweeper", "skip:7")])])]
    one = Run(tables, oracle)
    _, n1 = one.run(S, without=False)
    r1 = one.results(S, without=False)
    two = Run(tables, oracle)
    c1, p1 = two.run(S, without=False, defer=True)
    c2, p2 = two.run(S, without=False, defer=True)
    r2 = two.results(S, without=False)
    check(c1["a"].get("deferred", 0) > 0 and p1 + p2 < n1 and c2["a"].get("implied", 0) > 0,
          "defer: pass 1 defers, pass 2 finds implied cells; %d + %d cells instead of %d" % (p1, p2, n1))
    check(cs.score_report(r1, 12)["E"] == cs.score_report(r2, 12)["E"]
          and [g["gauntlet"] for g in r1["games"]] == [g["gauntlet"] for g in r2["games"]],
          "defer: the assembled results equal the single-pass run's")
    one.close()
    two.close()


def test_cap_exact():
    """V7's logic on synthetic data: scoring with the early-stop cap equals scoring with every cell run to 15, for
    BOTH forms under the chain-safe cap, and for the prefix form under the prefix cap."""
    rnd = random.Random(5)
    ks = {d: [rnd.choice([3, 4, 5, 6, None]) for _ in range(40)] for d in ("a", "b")}
    tables = {d: table(d, ks[d]) for d in ks}
    truth = {}

    def oracle(d, key, gi):
        if (d, key, gi) not in truth:
            truth[(d, key, gi)] = rnd.choice([None, None, (ks[d][gi] or 5) + rnd.randint(0, 9)])
            if truth[(d, key, gi)] is not None and truth[(d, key, gi)] > 15:
                truth[(d, key, gi)] = None
        return truth[(d, key, gi)]
    games = [sgame(i, i % 2 == 0, rnd.choice([6, 8, 10, None]),
                   [(3, "removal", "destroy:%d:creature:big" % cr.inject_turn(3, i % 2 == 0)),
                    (5, "sweeper", "destroy:%d:creature:all" % cr.inject_turn(5, i % 2 == 0))]) for i in range(6)]
    S = [sched(games)]
    for cap in ("chain", "prefix"):
        world = Run(tables, oracle)
        world.run(S, cap)
        res = world.results(S, cap)
        full = json.loads(json.dumps(res))
        for g in full["games"]:
            keys = cr.prefix_keys(cr.gauntlet_parity(g["on_the_play"]), g["effects"])
            for d, recs in g["gauntlet"].items():
                for r in recs:
                    if r["k"] is None or g["effects"][0]["inject"] > r["k"]:
                        r["prefix_k"] = [r["k"]] * len(keys)          # screened / S2: exact without a replay
                    else:
                        r["prefix_k"] = [oracle(d, key, r["gi"]) for key in keys]   # every cell run to 15
        forms = ("prefix", "chain") if cap == "chain" else ("prefix",)
        for form in forms:
            a = cs.score_report(res, 12, form)["E"]
            b = cs.score_report(full, 12, form)["E"]
            check(abs(a - b) < EPS, "V7 logic: %s cap is exact for the %s form (%.6f vs %.6f)" % (cap, form, a, b))
        world.close()


# -------------------------------------------------------------------------------------------------------------------
# deck_compare control guard
# -------------------------------------------------------------------------------------------------------------------

def fake_spec(base_path, arms):
    import deck_compare as dc
    counts = dict(arms["base"])
    return types.SimpleNamespace(arms=arms, counts=counts, base_path=base_path,
                                 name=os.path.splitext(os.path.basename(base_path))[0]), dc


def test_guard():
    import analyze_deck
    from pathlib import Path
    hin = os.path.join(ROOT, "decks/Hinata/Hinata.cod")
    base = analyze_deck.LoadDeckCounts(Path(hin), board="main")
    arm = dict(base)
    arm["Remand"] = 2
    arm["Ponder"] = base.get("Ponder", 0) + 1
    spec, dc = fake_spec(hin, {"base": base, "x": arm})
    try:
        dc.control_guard(spec, CARDS, verbose=False)
        check(False, "guard: a Remand swap on a goldfish-only deck is refused")
    except SystemExit as e:
        msg = str(e)
        check("Remand (counter_to_hand" in msg and "control_score" in msg and "Hinata.modes.json" in msg
              and "control_kind" in msg, "guard: refused with the section 8 message", msg)
    arm2 = dict(base)
    arm2["Crackle with Power"] = 3
    arm2["Ponder"] = base.get("Ponder", 0) + 1
    spec, dc = fake_spec(hin, {"base": base, "x": arm2})
    r = dc.control_guard(spec, CARDS, verbose=False)
    check(r["case"] == "goldfish" and r["control_cards"] == [] and set(r["classes"]) == {"Crackle with Power",
                                                                                          "Ponder"},
          "guard: an incidental (burn) swap keeps the goldfish verdict; every changed card classified", r["case"])
    # Worldfire: goldfish-credited, does not gate
    wf = os.path.join(ROOT, "decks/Worldfire/Worldfire.cod")
    wb = analyze_deck.LoadDeckCounts(Path(wf), board="main")
    a3 = dict(wb)
    a3["Worldfire"] = wb["Worldfire"] - 1
    a3["Ponder"] = wb.get("Ponder", 0) + 1
    spec, dc = fake_spec(wf, {"base": wb, "x": a3})
    r = dc.control_guard(spec, CARDS, verbose=False)
    check(r["case"] == "goldfish" and r["classes"]["Worldfire"]["goldfish_credited"],
          "guard: Worldfire is goldfish-credited and does not gate")
    # a control_score deck: control card -> control mode only (refuses goldfish); no control card -> goldfish + check
    tmp = tempfile.mkdtemp(prefix="crguard_")
    d = os.path.join(tmp, "decks", "Ctl")
    os.makedirs(d)
    shutil.copy(hin, os.path.join(d, "Ctl.cod"))
    with open(os.path.join(d, "Ctl.modes.json"), "w") as f:
        json.dump({"goldfish": True, "control_score": True}, f)
    spec, dc = fake_spec(os.path.join(d, "Ctl.cod"), {"base": base, "x": arm})
    try:
        dc.control_guard(spec, CARDS, verbose=False)
        check(False, "guard: control_score deck + control card -> control mode only")
    except SystemExit as e:
        check("control mode decides; goldfish not run" in str(e), "guard: control_score deck + control card -> "
                                                                  "control mode decides, goldfish not run", str(e))
    spec, dc = fake_spec(os.path.join(d, "Ctl.cod"), {"base": base, "x": arm2})
    r = dc.control_guard(spec, CARDS, verbose=False)
    check(r["case"] == "goldfish_with_check", "guard: control_score deck, no control card -> goldfish + check")
    shutil.rmtree(tmp)
    # deck context per ARM: Force of Vigor is land destruction only where Enchanted Evening is in the arm
    eep = os.path.join(ROOT, "decks/Enchanted Evening/Enchanted Evening.cod")
    eb = analyze_deck.LoadDeckCounts(Path(eep), board="main")
    a4 = dict(eb)
    a4["Enchanted Evening"] = 0
    a4["Force of Vigor"] = eb["Force of Vigor"] - 1
    spec, dc = fake_spec(eep, {"base": eb, "x": {k: v for k, v in a4.items() if v}})
    cl = dc.classify_edited(spec, CARDS)
    kinds_x = {f["kind"] for f in cl["Force of Vigor"]["arms"]["x"]["findings"]}
    kinds_b = {f["kind"] for f in cl["Force of Vigor"]["arms"]["base"]["findings"]}
    check("land_destruction" in kinds_b and "land_destruction" not in kinds_x and "Enchanted Evening" in cl
          and "x" not in cl["Enchanted Evening"]["arms"], "guard: deck context taken per arm's own counts")


def test_freeze_and_stats():
    """The freeze (USER 11-29): staleness keys on freeze.json, never HEAD; a run is ingested only when its launched
    binary is the frozen one; cache-stats counts reuse; the measured cost model fits a + b * rounds."""
    tmp = tempfile.mkdtemp(prefix="crfreeze_")
    try:
        bdir = os.path.join(tmp, "frozen")
        os.makedirs(bdir)
        binp = os.path.join(bdir, "mtg")
        with open(binp, "wb") as f:
            f.write(b"not really a binary")
        tree = subprocess.run(["git", "-C", ROOT, "rev-parse", "HEAD:src"], capture_output=True,
                              text=True).stdout.strip()
        mdir = os.path.join(tmp, "mapping")
        fz = cr.make_freeze(mdir, binp, tree, "vT")
        check(fz["src_tree"] == tree and os.path.exists(os.path.join(bdir, "cards.json"))
              and os.path.exists(os.path.join(bdir, "src/ai/data/heuristic_defaults.env")) and not cr.verify_freeze(fz),
              "freeze: freeze.json + the data copies beside the binary (cards.json, heuristic_defaults.env)")
        check(cr.freeze_tree(mdir)[0] == tree and cr.load_freeze(mdir)["version"] == "vT",
              "freeze: staleness keys on the freeze's tree")
        fake = dict(fz, src_tree="F" * 40)
        with open(os.path.join(mdir, cr.FREEZE_FILE), "w") as f:
            json.dump(fake, f)
        check(cr.freeze_tree(mdir)[0] == "F" * 40, "freeze: HEAD moving does not matter, the freeze names the tree")
        t = table("x", [5] * 40, src="F" * 40)
        try:
            cr.check_stale({"x": t}, {"x": {"deck": "decks/Burn/Burn.txt", "profile": "decks/Burn/Burn.profile.json"}},
                           False, mdir)
            check(False, "freeze: the baseline is checked against the freeze's tree")
        except SystemExit as e:
            check("src_tree" not in str(e), "freeze: a baseline at the freeze's tree is not stale on src", str(e))
        try:
            cr.make_freeze(mdir, binp, tree, "vT")
            check(False, "freeze: a dir frozen on another tree refuses a second freeze")
        except SystemExit:
            check(True, "freeze: a dir frozen on another tree refuses a second freeze (refresh = a new dir)")
        with open(os.path.join(bdir, "mtg"), "ab") as f:
            f.write(b"x")
        check(cr.verify_freeze(fz), "freeze: a changed binary breaks the freeze")
        # ingest's run check
        with open(os.path.join(mdir, cr.FREEZE_FILE), "w") as f:
            json.dump(dict(fz, binary_sha256=cr.sha256_file(binp)), f)
        run = os.path.join(tmp, "pass")
        os.makedirs(run)
        meta = {"src_tree": tree, "jobs": {}}
        check(any("launch.txt" in w for w in cr.check_run_freeze(meta, run, mdir)), "ingest: no launch.txt -> refused")
        with open(os.path.join(run, "launch.txt"), "w") as f:
            f.write("binary %s (frozen)\n" % binp)
        check(cr.check_run_freeze(meta, run, mdir) == [], "ingest: launched with the frozen binary -> accepted")
        with open(os.path.join(run, "launch.txt"), "w") as f:
            f.write("binary %s\n" % os.path.join(tmp, "nope"))
        check(cr.check_run_freeze(meta, run, mdir) != [], "ingest: another binary -> refused")
        # cache-stats: own vs reused
        ks = [5] * 40
        tables = {"x": table("x", ks)}
        g = sgame(0, True, 8, [(3, "removal", "destroy:3:creature:big")])
        g2 = sgame(1, True, 9, [(3, "removal", "destroy:3:creature:big")])
        S = [sched([g, g2])]
        sid = cr.stamp_id(cr.cell_stamp(tables["x"]))
        key = cr.prefix_keys(cr.gauntlet_parity(True), g["effects"])[0]
        cdir = os.path.join(tmp, "cache")
        os.makedirs(cdir)
        draw = [x for x in tables["x"]["games"] if not x["otp"]]
        with open(os.path.join(cdir, "x.jsonl"), "w") as f:
            for i, gg in enumerate(draw):
                f.write(json.dumps({"key": key, "gi": gg["gi"], "k_ctrl": 7, "censor_at": 15 if i else 9,
                                    "stamp": cr.cell_stamp(tables["x"]), "for": ["Ctrl"] if i % 2 else ["Other"]}) + "\n")
        r = cr.cache_stats(S, tables, cdir)
        check(r["stored"]["cells"] == 20 and r["stored"]["below_15"] == 1 and r["keys_shared"] == 1
              and r["lookups"]["cached"] == 20 and r["lookups"]["cached_own"] == 10
              and r["lookups"]["cached_other"] == 10, "cache-stats: stored, own vs reused, shared keys", r)
        check(sid and "reused from another consumer" in cr.format_cache_stats(r), "cache-stats: one line")
        check(cr.better({"censor_at": 15, "k_ctrl": None}, {"censor_at": 9, "k_ctrl": 7})
              and cr.better({"censor_at": 15, "k_ctrl": 8}, {"censor_at": 9, "k_ctrl": 7})
              and cr.better({"censor_at": 10, "k_ctrl": 7}, {"censor_at": 10, "k_ctrl": None})
              and not cr.better({"censor_at": 9, "k_ctrl": 7}, {"censor_at": 15, "k_ctrl": None}),
              "cache: the run at the higher max_turns stands for the cell (V9); a 15 run supersedes a capped kill")
        # measured cost model
        pd = os.path.join(tmp, "p1")
        os.makedirs(pd)
        jobs = {}
        out = []
        for j, (n, rounds, cap) in enumerate([(2, (5, 6), 8), (3, (4, -1, 7), 9), (1, (-1,), 6)]):
            name = "x__%d__c%d" % (j, cap)
            jobs[name] = {"deck": "x", "cap": cap, "gis": list(range(n))}
            played = sum(r if r > 0 else cap for r in rounds)
            out.append("%s: played=%d avg=0 digest=00 ms=1 units=1 cpu=%d" % (name, n, 1000 * n + 100 * played))
            with open(os.path.join(pd, name + ".wins"), "w") as f:
                for gi, r in enumerate(rounds):
                    f.write("%d %d d\n" % (gi, r))
        with open(os.path.join(pd, "meta.json"), "w") as f:
            json.dump({"jobs": jobs}, f)
        with open(os.path.join(pd, "batch.out"), "w") as f:
            f.write("\n".join(out) + "\n")
        mc = cr.measured_costs([pd])
        check(abs(mc["x"]["a"] - 1000) < 1e-6 and abs(mc["x"]["b"] - 100) < 1e-6 and len(mc["x"]["x"]) == 6,
              "measured cost: cpu = a * games + b * rounds fitted exactly", mc)
        c15 = cr.measured_cell_ms(mc, "x", 15, 0)
        c6 = cr.measured_cell_ms(mc, "x", 6, 0)
        check(c15 > c6 > 1000, "measured cost: an uncapped cell projects dearer than a capped one", (c15, c6))
    finally:
        shutil.rmtree(tmp)


def test_extra_cells():
    H = cr.MAP_H
    cells = {"a": [("k1", 1, 7), ("k1", 2, H)], "b": [("k2", 3, 5)]}
    n = cr.merge_extra_cells(cells, [{"deck": "a", "key": "k1", "gi": 1}, {"deck": "a", "key": "k1", "gi": 2},
                                     {"deck": "a", "key": "k3", "gi": 4}, {"deck": "a", "key": "k3", "gi": 4},
                                     {"deck": "c", "key": "k9", "gi": 0}], {"a": 1, "b": 1})
    check(n == 2 and cells["a"] == [("k1", 1, H), ("k1", 2, H), ("k3", 4, H)] and cells["b"] == [("k2", 3, 5)],
          "extra cells: a capped needed cell is raised to 15, one already at 15 or repeated is not counted, an unknown "
          "deck is ignored", (n, cells))


def test_body_screens():
    """v2 body screens (logs/control-mode/v2-screen.md): the deck classes, body copy, the fold."""
    # --- deck classes on synthetic cards.json entries
    cards = {"Land": {"types": ["Land"], "oracle_text": "{T}: Add {R}."},
             "Bolt": {"types": ["Instant"], "oracle_text": "Bolt deals 3 damage to any target."},
             "Bear": {"types": ["Creature"], "keywords": [], "oracle_text": ""},
             "Bird": {"types": ["Creature"], "keywords": ["Flying"], "oracle_text": "Flying"},
             "Maker": {"types": ["Sorcery"], "oracle_text": "Create two 1/1 white Soldier creature tokens."},
             "Animate": {"types": ["Enchantment"], "oracle_text": "Each other enchantment is a creature."},
             "Chooser": {"types": ["Land"], "oracle_text": "As this land enters, choose a creature type."},
             "Param": {"types": ["Artifact"], "oracle_text": "", "parameters": {"creates_tokens": 1}}}
    d = tempfile.mkdtemp(prefix="crscr_")

    def cls(lines, side=()):
        f = os.path.join(d, "x.txt")
        with open(f, "w") as fh:
            fh.write("\n".join(lines) + ("\nSideboard\n" + "\n".join(side) if side else "") + "\n")
        return cr.deck_attack_class(f, cards)[0]
    check(cls(["20 Land", "4 Bolt", "2 Chooser"]) == "no_attacker", "class: lands + burn (+ 'choose a creature "
                                                                       "type') can never attack")
    check(cls(["20 Land", "4 Bear"]) == "ground", "class: a ground creature")
    check(cls(["20 Land", "4 Bird"]) == "evasive", "class: every creature flies")
    cards["Shade"] = {"types": ["Creature"], "keywords": ["Shadow"], "oracle_text": ""}
    check(cls(["20 Land", "4 Shade"]) == "ground", "class: shadow is not modelled by CanBlock, so it is ground")
    check(cls(["20 Land"], ["1 Bear"]) == "ground", "class: the side board counts (a wish reaches it)")
    check(cls(["20 Land", "4 Maker"]) == "ground" and cls(["20 Land", "1 Animate"]) == "ground"
          and cls(["20 Land", "1 Param"]) == "ground", "class: a token maker / animator / token param is unreviewed")
    check(cls(["20 Land", "1 Unknown"]) == "ground", "class: a card not in cards.json is unknown, never exact")
    shutil.rmtree(d, ignore_errors=True)
    # --- keys
    check(cr.body_free_key("play|exile:4-15:creature:loop;body:4-15:4/4:name=W") == "play|exile:4-15:creature:loop"
          and cr.body_free_key("draw|body:5-15:3/3:name=P") is None and cr.has_body("draw|body:5-15:3/3:name=P")
          and not cr.has_body("play|wave:3"), "body_free_key / has_body")
    # --- copy: a schedule wave(r3) ; body(r4) ; body+removal(r6) (on the play: inject = round)
    g = sgame(0, True, 9, [(3, "removal", "destroy:3:creature:big"), (4, "blocker", "body:4-15:4/4:name=W"),
                           (6, "blocker", "body:6-15:3/3:name=P")])
    for e in g["effects"]:
        e["source"] = "deck:opal_body" if e["kind"] == "blocker" else "s"
    g["effects"][2] = cr.combine_parts(6, 6, [g["effects"][2],
                                              {"kind": "removal", "card": "o", "spec": "exile_until:6:nonland:big:ret=99",
                                               "source": "s"}])
    S = sched([g])
    t_copy, t_norm = table("th", [5, 5]), table("burn", [5, 5])
    t_copy["stamp"]["decklist_sha256"] = "other"
    tables = {"th": t_copy, "burn": t_norm}
    cr.COPY_SIDS.clear()
    infos0 = cr.key_infos([S], True)
    check(not any(i.get("virtual") for i in infos0.values()), "copy off: no virtual key")
    sid_c = cr.stamp_id(cr.cell_stamp(t_copy))
    cr.COPY_SIDS.add(sid_c)
    try:
        infos = cr.key_infos([S], False)          # full only: the body-free keys are VIRTUAL
        virt = sorted(k for k, i in infos.items() if i.get("virtual"))
        check(virt == ["draw|destroy:3:creature:big;exile_until:6:nonland:big:ret=99"], "copy: the body-free key of a full-only plan "
                                                                         "is a virtual key", virt)
        full = cr.game_keys(g, False)["full"]
        cache = {(sid_c, "draw|destroy:3:creature:big", 1): {"k_ctrl": 7, "censor_at": 15}}
        gg = {"gi": 1, "k": 5}
        st, v, _ = cr.classify_cell(full[1], infos[full[1]], gg, cache, sid_c, infos)
        check(st == "copied" and v == 7, "copy: wave;body reads the wave cell (7)", (st, v))
        st, v, _ = cr.classify_cell(full[2], infos[full[2]], gg, cache, sid_c, infos)
        check(st == "copy_wait", "copy: wave;body;body+O-Ring waits on its body-free cell (needed)", st)
        sid_n = cr.stamp_id(cr.cell_stamp(t_norm))
        st, _, _ = cr.classify_cell(full[1], infos[full[1]], gg, {}, sid_n, infos)
        check(st == "needed", "copy: a deck outside the class is unchanged")
        g1 = sgame(0, True, 9, [(4, "blocker", "body:4-15:4/4:name=W")])
        i1 = cr.key_infos([sched([g1])], False)
        k1 = cr.game_keys(g1, False)["full"][0]
        st, v, _ = cr.classify_cell(k1, i1[k1], gg, {}, sid_c, i1)
        check(st == "copied" and v == 5, "copy: a body-only first level is the undisrupted game (its base kill)")
        _i, cells, counts, _b = cr.enumerate_cells([S], tables, False, "none", tempfile.gettempdir() + "/crscr_none",
                                                   n=4)
        keys_c = sorted({k for k, _gi, _c in cells.get("th", [])})
        keys_n = sorted({k for k, _gi, _c in cells.get("burn", [])})
        check(not any(cr.has_body(k) for k in keys_c) and "draw|destroy:3:creature:big;exile_until:6:nonland:big:ret=99" in keys_c,
              "copy: the class deck measures only body-free keys (the virtual one included)", keys_c)
        check(len(keys_n) == 3 and not any(_i[k].get("virtual") for k in keys_n),
              "copy: the other deck measures every full key and no virtual key", keys_n)
    finally:
        cr.COPY_SIDS.clear()
    # --- fold
    eff = [dict(e) for e in g["effects"]]
    fo = cr.fold_body_levels(eff)
    check(len(fo) == 2 and fo[1]["round"] == 6 and fo[1]["inject"] == 4 and fo[1].get("folded")
          and [p["spec"] for p in fo[1]["parts"]][0] == "body:4-15:4/4:name=W",
          "fold: the r4 body joins the r6 effect (credited r6, injected on 4)", fo)
    check(set(cr.prefix_keys("play", fo)) <= set(cr.prefix_keys("play", eff))
          and cr.prefix_keys("play", fo)[-1] == cr.prefix_keys("play", eff)[-1],
          "fold: the kept keys are a subset of the unfolded keys, ending on the same full key")
    wo = cr.drop_kind(fo, "blocker")
    check([(e["round"], e["inject"]) for e in wo] == [(3, 3), (6, 6)],
          "fold: -blocker gives the unfolded -blocker row (the O-Ring at r6, injected on 6)", wo)
    tr = cr.fold_body_levels([eff[0], eff[1], dict(eff[1], round=5, inject=5, spec="body:5-15:1/1:name=E")])
    check(len(tr) == 2 and tr[1]["round"] == 5 and tr[1]["inject"] == 4 and len(tr[1]["parts"]) == 2,
          "fold: trailing body-only effects are ONE last level", tr)
    check(cr.fold_body_levels([eff[0]]) == [eff[0]], "fold: a schedule without bodies is unchanged")
    # prefix form: dropping terms never lowers E; with the same cells the fold E >= the unfolded E
    w, ds = 9, [1.0, 3.0, 4.0]
    e_un = cs.pair_score(w, [e["round"] for e in eff], ds, "prefix")
    e_fo = cs.pair_score(w, [e["round"] for e in fo], [ds[0], ds[2]], "prefix")
    check(e_fo >= e_un, "fold: prefix-form E never falls (%.2f >= %.2f)" % (e_fo, e_un))


def test_ee_perms():
    # v5 Q5: our enchantments as objects. Wave alone at r3, Opalescence at r4 (the loop), Enchanted Evening at r5.
    lines = [L(3, "Parallax Wave", 10, "enter"), L(4, "Opalescence", 20, "enter"), L(5, "Enchanted Evening", 40, "enter")]
    evs = cr.parse_sched(lines)
    lst = evs[next(iter(evs))]
    eff, _ = Q5_BUILD(lst, 0, 12, INFO, False, True)
    allspec = ";".join(e["spec"] for e in eff)
    check("wave:4:src=10" in allspec, "the Wave's own effect names its permanent", allspec)
    check("perm:4-4:4:id=10:name=Parallax Wave" in allspec, "the Wave is a perm while not animated", allspec)
    check(":src=10|20" in allspec and "loop" in allspec, "the loop needs the Wave and the Opalescence", allspec)
    check("zero_toughness:6-15:land:src=40|20" in allspec, "the land lock needs Enchanted Evening and Opalescence",
          allspec)
    check("body:5-15:4/4:id=10:src=20:name=Parallax Wave" in allspec, "an animated Wave is a body with its id", allspec)
    check(not any(all(p.get("source") == cr.PERM_SOURCE for p in cr.effect_parts(e)) for e in eff
                  if any(x["round"] == e["round"] for x in eff if x is not e)),
          "a perm-only effect never shares a round with another effect (perm_merge)", [e["spec"] for e in eff])
    old, _ = Q5_BUILD(lst, 0, 12, INFO, False, True, cr.DEFAULT_BODY_MERGE, False)
    oldspec = ";".join(e["spec"] for e in old)
    check("perm:" not in oldspec and "src=" not in oldspec and "id=" not in oldspec,
          "with_perms=False is the pre-Q5 schedule", oldspec)
    check([e["spec"] for e in cr.drop_kind(eff, cr.PERM_KIND)] != [], "the permanents are a droppable kind")
    # every emitted spec parses in the harness grammar's shape (src groups of numbers)
    for e in eff:
        for part in e["spec"].split(";"):
            for f in part.split(":"):
                if f.startswith("src="):
                    check(all(x.isdigit() for g in f[4:].split("|") for x in g.split(",")), "src= holds numbers", f)


def main():
    test_ee_perms()
    test_parser()
    test_real_lines()
    test_timing()
    test_ee_mapping()
    test_bodies()
    test_body_merge()
    test_subsamples()
    test_keys()
    test_cells()
    test_manifest()
    test_round_trip()
    test_v1_v3_v4()
    test_cap_exact()
    test_defer()
    test_freeze_and_stats()
    test_guard()
    test_extra_cells()
    test_body_screens()
    print()
    if FAILS:
        print("%d FAILED" % len(FAILS))
        return 1
    print("all control_replay checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
