#!/usr/bin/env python3
"""Verify the current Merfolk witness against its census and old T4 bound."""

import collections
import gzip
import json
import re
from pathlib import Path

here = Path(__file__).resolve().parent
logs = here.parents[1]
old = logs / "merfolk658"
screen = here.parent / "merfolk-current-coverage-wins-complete"
manifest = json.loads((here / "manifest.json").read_text())
assert len(manifest["jobs"]) == 2
assert {j["seed"] for j in manifest["jobs"]} == {30005001}
assert {j["game_index"] for j in manifest["jobs"]} == {5001}
assert {j["games"] for j in manifest["jobs"]} == {1}

old_result = json.loads((old / "merfolk658-result.json").read_text())
assert old_result["status"] == "COMPLETE"
assert old_result["matched_historical_physical_board_hand_and_opponent_life"]
assert old_result["opponent_life"] == 17
assert old_result["maximum_damage_this_turn"] == 8
assert old_result["original_normal_win_turn"] == old_result["trial_normal_win_turn"] == 5
with gzip.open(old / "merfolk658-t4.out.gz", "rt") as stream:
    decision_text = stream.read().split("<<<CLAUDE_DECISION>>>", 1)[1].split("<<<END_DECISION>>>", 1)[0]
old_t4 = json.loads(decision_text)
assert old_t4["turn"] == 4 and old_t4["phase"] == "pre_main"

def field(board):
    return {(card["cardName"], card["card"]) for card in board}

def old_field(board):
    return {(card["name"], card["num"]) for card in board}

expected_hand = {card["num"] for card in old_t4["me"]["hand"]}
assert expected_hand == {7, 30, 55, 35}

counts = collections.Counter()
pattern = re.compile(r"^\[mana-oracle\] (ORACLE-GAP|APPLY-DROP) seed=30005001 "
                     r"job=merfolk_turns@(off|augideal)\S+ gi=\d+ T(\d+)")
for line in (here / "batch.err").read_text().splitlines():
    match = pattern.match(line)
    if match:
        counts[match[2], match[1], int(match[3])] += 1
for arm in ("off", "augideal"):
    job = f"merfolk_turns@{arm}__seed30005001"
    assert (here / "wins" / f"{job}.wins").read_text().strip() == "5001 5 922fc0c985ca7923"
    assert (here / "wins" / f"{job}.units").read_text().strip() == "5001 15276"
    screen_rows = (screen / "wins" / f"merfolk_turns@{arm}__g5000.wins").read_text().splitlines()
    assert "5001 5 922fc0c985ca7923" in screen_rows
    trace = json.loads((here / "traces" / f"{job}_gi5001.json").read_text())
    t4 = next(t["boardAfter"] for t in trace["turns"] if t["turn"] == 4 and t["phase"] == "DRAW")
    assert t4["playerLife"] == old_t4["me"]["life"] == 20
    assert t4["opponentLife"] == old_t4["opponent"]["life"] == 17
    assert field(t4["battlefield"]) == old_field(old_t4["me"]["battlefield"])
    assert field(t4["opponentBattlefield"]) == old_field(old_t4["opponent"]["battlefield"])
    assert set(t4["hand"]) == expected_hand
    assert all(not card["tapped"] for card in t4["battlefield"])
    t4_combat = next(t["boardAfter"] for t in trace["turns"] if t["turn"] == 4 and t["phase"] == "COMBAT")
    assert t4_combat["opponentLife"] == 9
    t4_main = next(t for t in trace["turns"] if t["turn"] == 4 and t["phase"] == "MAIN_1")
    assert any(a.get("card") == 46 and a.get("type") == "CAST_SPELL" for a in t4_main["actions"])
    t5_draw = next(t for t in trace["turns"] if t["turn"] == 5 and t["phase"] == "DRAW")
    assert any(a.get("card") == 2 and a.get("type") == "DRAW" for a in t5_draw["actions"])
    assert counts[arm, "ORACLE-GAP", 4] == 4
    assert counts[arm, "ORACLE-GAP", 5] == 48
    assert counts[arm, "APPLY-DROP", 4] == 1
assert len(counts) == 6
print("verified: both current T4 boards match the old 8-damage bound; T5 wins and gap counts match")
