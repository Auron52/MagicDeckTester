#!/usr/bin/env python3
"""Keyword-audit census (ctrl-keyword-audit): ONE pooled manifest, run once per binary (frozen v4 / the audit build):
  (1) arm (a) cells (--ctrl-block rule --ctrl-attack hold, cap none, bodies schedule, no without) for a random subset of
      the EE control games x gauntlet seeds x the decks the audit touched, built by control_replay.py make into an EMPTY
      scratch mapping dir carrying the v4 freeze (the ctrl-doubleblock census recipe);
  (2) goldfish identity jobs: the baseline40-v4 jobs of the touched decks (ctrl_block 0) at 3 games each, plus 40
      arm-(a) cells of the touched decks with ctrl_block / ctrl_attack REMOVED (injection on, blocking off), 2 games.
Split into halves A / B by weight (two 2-slot lane jobs per binary)."""
import json, os, random, shutil, subprocess, sys

W = "/workspaces/MagicDeckTester/.claude/worktrees/ctrl-keyword-audit"
C = "/workspaces/MagicDeckTester/.claude/worktrees/control-mode"
D = "/workspaces/MagicDeckTester/build/scratch/ctrl-keyword-audit/census"
sys.path.insert(0, os.path.join(W, "scripts"))
import control_replay as cr  # noqa: E402

SCHED = os.path.join(C, "logs/control-mode/schedule/v4/Enchanted_Evening.bodies.json")
BASE = os.path.join(C, "logs/control-mode/baseline40-v4")
FREEZE = os.path.join(C, "logs/control-mode/mapping-v4/freeze.json")
DECKS = "auras,bruna,alchemist,elves,minotaur,gods,beasts,pd,kittyv3,colossus,knights,whiteknights,snow"
NGAMES = int(os.environ.get("CENSUS_EE_GAMES", "20"))
SEEDS = os.environ.get("CENSUS_SEEDS", "5")

os.makedirs(D, exist_ok=True)
os.makedirs(os.path.join(D, "map_v4"), exist_ok=True)
shutil.copy(FREEZE, os.path.join(D, "map_v4", "freeze.json"))
sch = cr.load_schedules([SCHED])[0]
gis = cr.make_games_subset(sch, NGAMES, 20261204)
sub = {"format": cr.SUBSET_FORMAT, "deck": sch["deck"], "schedule": SCHED, "n": len(gis), "seed": 20261204,
       "how": "make_games_subset", "gis": gis}
json.dump(sub, open(os.path.join(D, "subset.json"), "w"), indent=1)
run = os.path.join(D, "cells")
subprocess.check_call([sys.executable, os.path.join(W, "scripts/control_replay.py"), "make", run,
                       "--schedule", SCHED, "--baseline-dir", BASE, "--decks", DECKS,
                       "--mapping-dir", os.path.join(D, "map_v4"), "--cap", "none", "--ctrl-block", "rule",
                       "--ctrl-attack", "hold", "--games-subset", os.path.join(D, "subset.json"),
                       "--gauntlet-seeds", SEEDS, "--no-without"])
cells = json.load(open(os.path.join(run, "manifest.json")))["jobs"]
keys = DECKS.split(",")
base = json.load(open("/workspaces/MagicDeckTester/build/scratch/control-mode/v4prep/baseline40/manifest.json"))["jobs"]
gold = []
for j in base:
    if not any(j["name"].startswith(k + "_") or j["name"] == k for k in keys):
        continue
    k = dict(j)
    k["games"] = 3
    k["name"] = "GF__" + j["name"]
    gold.append(k)
arm_a = json.load(open("/workspaces/MagicDeckTester/build/scratch/control-mode/ee_replay_v4/a_pass1/manifest.json"))["jobs"]
arm_a = [j for j in arm_a if any(j["name"].startswith(k + "__") for k in keys)]
for j in random.Random(7).sample(arm_a, min(40, len(arm_a))):
    k = {x: v for x, v in j.items() if x not in ("ctrl_block", "ctrl_attack", "skip_games")}
    k["games"] = 2
    k["name"] = "GI__" + j["name"]
    gold.append(k)
jobs = sorted(cells + gold, key=lambda j: -j.get("weight", 0))
a, b, wa, wb = [], [], 0, 0
for j in jobs:
    if wa <= wb:
        a.append(j); wa += j.get("weight", 0)
    else:
        b.append(j); wb += j.get("weight", 0)
json.dump({"jobs": a}, open(os.path.join(D, "manifest_A.json"), "w"), indent=1)
json.dump({"jobs": b}, open(os.path.join(D, "manifest_B.json"), "w"), indent=1)
ncell = sum(j["games"] - len(j.get("skip_games", [])) for j in cells)
print("census: %d cell jobs (%d games) + %d goldfish identity jobs (%d games); halves %d / %d jobs"
      % (len(cells), ncell, len(gold), sum(j["games"] for j in gold), len(a), len(b)))
print("gold decks:", sorted(set(j["name"].split("__")[1].split("_")[0] for j in gold)))
