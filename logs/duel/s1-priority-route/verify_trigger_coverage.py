#!/usr/bin/env python3
"""Require the targeted split-route fixtures to reach their attack triggers."""

import glob
import json
import pathlib
import sys


root = pathlib.Path(sys.argv[1])
fixtures = {
    "guide": ("Goblin Guide", 8100002, 1),
    "ulamog": ("Ulamog, the Ceaseless Hunger", 8100020, 19),
}

for fixture, (card, seed, game_index) in fixtures.items():
    for route in ("inproc", "split"):
        paths = glob.glob(str(root / fixture / route / "duel_s*.json"))
        if len(paths) != 1:
            raise SystemExit(f"FAIL {fixture}/{route}: expected one duel trace, got {len(paths)}")
        trace = json.loads(pathlib.Path(paths[0]).read_text())
        side = trace["sides"]["B"]
        if (side["seed"], side["gameIndex"]) != (seed, game_index):
            raise SystemExit(f"FAIL {fixture}/{route}: wrong B deal {side}")
        attacks = [step for step in trace["steps"]
                   if step.get("kind") == "DECLARE_ATTACK" and step.get("actor") == "B"
                   and card in step.get("text", "")]
        if not attacks:
            raise SystemExit(f"FAIL {fixture}/{route}: no {card} declaration")
        if fixture == "ulamog":
            exiles = [step for step in trace["steps"]
                      if step.get("kind") == "SYNC" and step.get("actor") == "A"
                      and "exile-top 20" in step.get("text", "")
                      and step.get("round") in {attack["round"] for attack in attacks}]
            if not exiles:
                raise SystemExit(f"FAIL {fixture}/{route}: no matching exile-top 20 effect")
        print(f"PASS {fixture}/{route}: {len(attacks)} {card} attacks, "
              f"B seed={seed} game_index={game_index}")
