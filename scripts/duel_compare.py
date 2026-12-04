#!/usr/bin/env python3
"""Duel S1 experiment driver (docs/design/true-1v1-scoping.md section 3.1; docs/design/duel-s1-plan.md section 6.6).

  make   <outdir> [--decks k,..] [--pairs 100] [--arms A,B,Bnb,Bnr,Brule] [--rule-pairs 50] [--sample-seed S]
         ONE pooled manifest: for each gauntlet deck, `--pairs` (EE game, gauntlet game) pairs drawn from the cached
         control-mode cells (EE's 200 control games x the deck's 10 opposite-parity baseline seeds; half per EE parity,
         fixed sampling seed), one duel job per pair per arm, PLUS the solo goldfish games the pairs come from (EE's
         200 control games with the S0 job spec, each deck's baseline gi 0..19 with its baseline job spec), so the
         duel's cost and the cache's identity are measured on the same binary in the same batch.
  report <outdir> [--json out.json]
         (a) cost per duel vs the solo goldfish games; (b) per deck, control mode's paired prediction vs the duel;
         (c) how well EE's solo-game features (and the S0 open-loop block replay) predict the duel outcome.

Arms (side A = Enchanted Evening, side B = the gauntlet deck; plan section 3.7 manifest keys):
  A     one-way duel = control mode made explicit: nobody blocks, the gauntlet's effects reach EE as damage only, both
        sides lose only to the OTHER side's damage (own life payments never count), and
        EE sees the gauntlet's life as 20 minus EE's damage (its lifegain never reaches the race).
  B     the two-way S1 duel: searched blocks both ways, the full channel both ways.
  Bnb   B without the gauntlet's blocks (EE's attacks are never blocked).
  Bnr   B without the gauntlet's removal / bounce / tap on EE (its channel carries damage only; blocks stay).
  Brule B with RulePlan blocks on both sides instead of searched ones (the USER's open question, scoping Q1). Only
        on the first `--rule-pairs` pairs of each deck.
  R     B with the RACE-AWARE lookahead on both sides (plan 6.1): inside each side's search the projected opponent
        attacks at its notional turns (DuelChannel.h LookaheadOpponentCombat).
  Ra    B with the race-aware lookahead on EE's side only.
  Bnk   B with the GAUNTLET deck's keep table detached (exh_profile "none": it mulligans like EE, which has none);
        only on the decks named by --nk-decks. B vs Bnk sizes what a keep table is worth in a duel (USER 2026-12-04:
        EE "will be punished by its lack of a profile").

Duel jobs carry "same_seed_inflight": 1 (one duel per EE seed in flight) so the shared mulligan (L1) is computed once
per seed and copied into the others; `--no-share` turns the sharing off ("share_mulligan": false) and `--no-solo`
leaves the solo goldfish games out (a re-run that compares against an earlier run's solo games).

A duel pair is a race WIN for EE iff side A wins by round H (the control horizon, 12), the same event control mode's
race_win scores. "win15" (by the duel's max_turns, 15) is reported beside it.
"""
import argparse
import json
import math
import os
import random
import re
import sys
from collections import Counter, defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import control_score as cs  # noqa: E402

CM = "/workspaces/MagicDeckTester/.claude/worktrees/control-mode"   # the cache; overridable with --control-mode
DECKS = ["stompy", "burn", "dragons", "critter", "creature_giving", "antilife", "mill", "spirits", "merfolk",
         "giants", "elementals", "pd", "breaching"]
EE_DECK = "decks/Enchanted Evening/Enchanted Evening.cod"
EE_PROFILE = "decks/Enchanted Evening/Enchanted Evening.profile.json"
EE_SEED = 8200001
G_SEED = 8100001
H = 12
MAX_TURNS = 15
FORM = "chain"
ARMS = {
    "A": {"a_blocks": "none", "b_blocks": "none", "b_channel": "damage", "b_life": "taken", "a_life": "taken"},
    "B": {},
    "Bnb": {"b_blocks": "none"},
    "Bnr": {"b_channel": "damage"},
    "Brule": {"blocks": "rule"},
    "R": {"race": "on"},
    "Ra": {"a_race": "on"},
    "Bnk": {"exh_profile": "none"},
}
CENSUS = "destroy:1-15:land:999;destroy:1-15:creature:999;discard:1-15:card:999;tap:1-15:land:999;tap:1-15:creature:999"
EE_LOG_CARDS = {
    "Calming Verse": ["sweeper/enchantments", "sweeper/all_permanents", "land_destruction/all"],
    "Enchanted Evening": ["land_destruction/all", "lock_piece", "blocker"],
    "Enchantress's Presence": ["blocker"], "Exploration": ["blocker"],
    "Force of Vigor": ["removal/art_ench", "land_destruction"],
    "Oblivion Ring": ["removal/exile_until", "blocker"],
    "Opalescence": ["blocker", "land_destruction/all", "lock_piece", "lock_piece/wave_opal"],
    "Parallax Wave": ["removal/exile_until", "lock_piece/wave_opal", "blocker"],
    "Sterling Grove": ["lock_piece", "blocker"]}


def load(cm, decks=DECKS):
    res = json.load(open(os.path.join(cm, "logs/control-mode/ee-v2-d-results.json")))
    base = {}
    for d in decks:
        base[d] = json.load(open(os.path.join(cm, "logs/control-mode/baseline40-v4", d + ".json")))
    return res, base


def sample_pairs(res, decks, n, seed):
    rng = random.Random(seed)
    games = res["games"]
    pairs = []
    for d in decks:
        for play in (True, False):
            cells = [(g["game"], r["gi"]) for g in games if bool(g["on_the_play"]) == play for r in g["gauntlet"][d]]
            cells.sort()
            pick = rng.sample(cells, n // 2)
            for eg, gi in sorted(pick):
                pairs.append({"deck": d, "ee_game": eg, "ee_seed": EE_SEED + eg, "ee_play": play,
                              "g_gi": gi, "g_seed": G_SEED + gi})
    # interleave the parities per deck so the first --rule-pairs of a deck hold both
    out = []
    for d in decks:
        ps = [p for p in pairs if p["deck"] == d]
        a = [p for p in ps if p["ee_play"]]
        b = [p for p in ps if not p["ee_play"]]
        for x, y in zip(a, b):
            out += [x, y]
    return out


def cmd_make(a):
    decks = a.decks.split(",") if a.decks else DECKS
    res, base = load(a.control_mode, decks)
    arms = a.arms.split(",")
    pairs = sample_pairs(res, decks, a.pairs, a.sample_seed)
    jobs = []
    # The solo games first (LPT: the EE games are the long ones). ONE JOB PER GAME, so the batch's per-job cpu line
    # is the per-game cost the duel on the same seeds is compared with.
    for eg in ([] if a.no_solo else sorted({p["ee_game"] for p in pairs})):
        jobs.append({"name": "solo__ee__e%03d" % eg, "deck": EE_DECK, "profile": EE_PROFILE, "games": 1,
                     "seed": EE_SEED + eg, "game_index": eg, "max_turns": MAX_TURNS, "ctrl_log_cards": EE_LOG_CARDS,
                     "weight": 9000000})
    for d in ([] if a.no_solo else decks):
        b = base[d]
        for gi in sorted({p["g_gi"] for p in pairs if p["deck"] == d}):
            jobs.append({"name": "solo__%s__g%02d" % (d, gi), "deck": b["deck_file"], "profile": b["profile"],
                         "games": 1, "seed": G_SEED + gi, "game_index": gi, "budget_ms": b["stamp"]["budget_ms"],
                         "max_turns": MAX_TURNS, "ctrl_record": True, "ctrl_inject": CENSUS,
                         "weight": int(b["cpu_ms"]) // 40})
    per_deck_i = Counter()
    for p in pairs:
        d = p["deck"]
        b = base[d]
        i = per_deck_i[d]
        per_deck_i[d] += 1
        for arm in arms:
            if arm == "Brule" and i >= a.rule_pairs:
                continue
            if arm == "Bnk" and d not in (a.nk_decks.split(",") if a.nk_decks else []):
                continue
            duel = {"deck": b["deck_file"], "profile": b["profile"], "seed": p["g_seed"], "game_index": p["g_gi"],
                    "budget_ms": b["stamp"]["budget_ms"]}
            duel.update(ARMS[arm])
            if a.no_share:
                duel["share_mulligan"] = False
            job = {"name": "%s__%s__e%03d_g%02d" % (arm, d, p["ee_game"], p["g_gi"]), "deck": EE_DECK,
                   "profile": EE_PROFILE, "games": 1, "seed": p["ee_seed"], "game_index": p["ee_game"],
                   "max_turns": MAX_TURNS, "duel": duel, "weight": 40000}
            if not a.no_share:
                job["same_seed_inflight"] = 1
            jobs.append(job)
    os.makedirs(a.outdir, exist_ok=True)
    json.dump({"jobs": jobs}, open(os.path.join(a.outdir, "manifest.json"), "w"), indent=0)
    json.dump({"pairs": pairs, "arms": arms, "rule_pairs": a.rule_pairs, "sample_seed": a.sample_seed,
               "decks": decks}, open(os.path.join(a.outdir, "pairs.json"), "w"), indent=1)
    n_duel = sum(1 for j in jobs if "duel" in j)
    n_solo = sum(1 for j in jobs if j["name"].startswith("solo__"))
    print("manifest: %d jobs (%d duels over %d pairs, arms %s; %d solo games)"
          % (len(jobs), n_duel, len(pairs), ",".join(arms), n_solo))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--control-mode", default=CM, help="the feature/control-mode checkout holding the cache")
    sub = ap.add_subparsers(dest="cmd", required=True)
    m = sub.add_parser("make")
    m.add_argument("outdir")
    m.add_argument("--decks", default="")
    m.add_argument("--pairs", type=int, default=100)
    m.add_argument("--arms", default="A,B,Bnb,Bnr,Brule")
    m.add_argument("--rule-pairs", type=int, default=50)
    m.add_argument("--sample-seed", type=int, default=20261204)
    m.add_argument("--no-solo", action="store_true")
    m.add_argument("--no-share", action="store_true")
    m.add_argument("--nk-decks", default="", help="decks that also get the Bnk arm (keep table detached)")
    r = sub.add_parser("report")
    r.add_argument("outdir")
    r.add_argument("--json", default="")
    r.add_argument("--s0-traces", default="/workspaces/MagicDeckTester/build/scratch/true-1v1-s0/run1/traces")
    r.add_argument("--cards", default=os.path.join(ROOT, "src/cards/data/cards.json"))
    a = ap.parse_args()
    if a.cmd == "make":
        cmd_make(a)
    else:
        import duel_report
        duel_report.report(a)


if __name__ == "__main__":
    main()
