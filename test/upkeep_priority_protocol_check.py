#!/usr/bin/env python3
"""Exercise the real engine menu writer on a fixed physical upkeep board; no server."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
parser.add_argument("--bin", type=Path)
args = parser.parse_args()
root = args.root.resolve()
binary = (args.bin or root / "build/Release/mtg").resolve()
with tempfile.TemporaryDirectory(prefix="upkeep-protocol-") as directory:
    scratch = Path(directory)
    deck = scratch / "fixture.cod"
    deck.write_text('<cockatrice_deck version="1"><deckname>Upkeep protocol</deckname><zone name="main">'
                    '<card number="20" name="Forest"/><card number="4" name="Arbor Elf"/>'
                    '<card number="4" name="Wild Growth"/></zone></cockatrice_deck>')
    scenario = {
        "deck": str(deck), "turn": 3,
        "env": {"MTG_HUMAN_PLAY": "1", "MTG_UNPRUNED": "1"},
        "battlefield": [{"name": "Arbor Elf"}, {"name": "Arbor Elf"},
                        {"name": "Forest", "tapped": False}, {"name": "Forest", "tapped": True},
                        {"name": "Wild Growth", "equips": "Forest"}, {"name": "Generator Servant"}],
        "expect_upkeep_menu": [{"kind": "activation", "count": 4}, {"kind": "pass", "count": 1}]
    }
    fixture = scratch / "board.json"
    fixture.write_text(json.dumps(scenario))
    result = subprocess.run([str(binary), "--scenario", str(fixture)], cwd=root,
                            capture_output=True, text=True)
    assert result.returncode == 0, result.stdout + result.stderr
    first, last = result.stdout.index("{"), result.stdout.rindex("}")
    decision = json.loads(result.stdout[first:last + 1])
    assert decision["type"] == "upkeep_priority"
    options = decision["options"]
    assert [option["index"] for option in options] == list(range(len(options)))
    activations = [option for option in options if option["kind"] == "activation"]
    pairs = {(option["activation_source_number"], option["activation_target_number"]) for option in activations}
    sources = {source for source, _ in pairs}
    targets = {target for _, target in pairs}
    assert len(sources) == len(targets) == 2 and len(pairs) == 4
    assert len({option["label"] for option in activations}) == 4
    for option in activations:
        assert f'#{option["activation_source_number"]}' in option["label"]
        assert f'#{option["activation_target_number"]}' in option["label"]
    mana = [option for option in options if option["kind"] == "mana"]
    assert mana and all(option["card_number"] > 0 for option in mana)
    assert all(f'#{option["card_number"]}' in option["label"] for option in mana)
    forests = [option for option in mana if option["name"] == "Forest"]
    assert forests and all(option["mana_amount"] == 2 for option in forests)
    servant = [option for option in mana if option["name"] == "Generator Servant"]
    assert servant and all(option["mana_sacrifice"] and option["mana_amount"] == 2 for option in servant)
    assert all("sacrifice" in option["label"].lower() and "2 mana" in option["label"] for option in servant)
    print("upkeep engine protocol: 4 exact Arbor/Forest source-target pairs and distinct labels PASS")

    # Exercise the same C++ writer with a current hand-tutor resolution.
    scenario["battlefield"] = []
    scenario["upkeep_menu_spell"] = {"name": "Diabolic Intent", "number": 9001}
    scenario["expect_upkeep_menu"] = [{"kind": "pass", "count": 0}]
    fixture.write_text(json.dumps(scenario))
    result = subprocess.run([str(binary), "--scenario", str(fixture)], cwd=root,
                            capture_output=True, text=True)
    assert result.returncode == 0, result.stdout + result.stderr
    first, last = result.stdout.index("{"), result.stdout.rindex("}")
    decision = json.loads(result.stdout[first:last + 1])
    tutors = [option for option in decision["options"] if option["kind"] == "tutor_resolution"]
    assert tutors and all(option["card_number"] == 9001 for option in tutors)
    assert all("put into your hand:" in option["label"] for option in tutors)
    assert all("put on top" not in option["label"] for option in tutors)
    print("upkeep engine protocol: Intent current resolution destination label PASS")

    scenario.pop("upkeep_menu_spell")
    scenario["upkeep_menu_window"] = "cleanup"
    scenario["battlefield"] = [{"name": "Forest"}]
    scenario["expect_upkeep_menu"] = [{"kind": "pass", "count": 1}]
    fixture.write_text(json.dumps(scenario))
    result = subprocess.run([str(binary), "--scenario", str(fixture)], cwd=root,
                            capture_output=True, text=True)
    assert result.returncode == 0, result.stdout + result.stderr
    first, last = result.stdout.index("{"), result.stdout.rindex("}")
    decision = json.loads(result.stdout[first:last + 1])
    assert decision["priority_window"] == "cleanup"
    passes = [option for option in decision["options"] if option["kind"] == "pass"]
    assert len(passes) == 1 and "another cleanup" in passes[0]["label"]
    assert [option["index"] for option in decision["options"]] == list(range(len(decision["options"])))
    print("cleanup engine protocol: exact response indices and repeat-cleanup pass label PASS")
    scenario["upkeep_menu_window"] = "attack"
    scenario["battlefield"] = [{"name": "Emrakul, the Aeons Torn"},
                                {"name": "Ulamog, the Ceaseless Hunger"}]
    scenario["expect_upkeep_menu"] = [{"kind": "attack_trigger", "count": 2}, {"kind": "pass", "count": 0}]
    fixture.write_text(json.dumps(scenario))
    result = subprocess.run([str(binary), "--scenario", str(fixture)], cwd=root, capture_output=True, text=True)
    assert result.returncode == 0, result.stdout + result.stderr
    first, last = result.stdout.index("{"), result.stdout.rindex("}")
    decision = json.loads(result.stdout[first:last + 1])
    assert decision["priority_window"] == "attack"
    assert all(option["kind"] == "attack_trigger" for option in decision["options"])
    assert {option["trigger_count"] for option in decision["options"]} == {6, 20}
    assert all(option["defender_head"] == 1 and option["card_number"] > 0 for option in decision["options"])
    assert all(f'#{option["card_number"]}' in option["label"] for option in decision["options"])
    scenario["attack_menu_resolved"] = True
    scenario["expect_upkeep_menu"] = [{"kind": "pass", "count": 1}]
    fixture.write_text(json.dumps(scenario))
    result = subprocess.run([str(binary), "--scenario", str(fixture)], cwd=root, capture_output=True, text=True)
    assert result.returncode == 0, result.stdout + result.stderr
    first, last = result.stdout.index("{"), result.stdout.rindex("}")
    decision = json.loads(result.stdout[first:last + 1])
    assert any(option["kind"] == "pass" and "continue combat" in option["label"] for option in decision["options"])
    print("attack engine protocol: captured physical source/head/count order and combat-close labels PASS")
    scenario.pop("attack_menu_resolved")
    scenario.pop("upkeep_menu_window")
    scenario.pop("expect_upkeep_menu")
    scenario["battlefield"] = [{"name": "Ulamog, the Ceaseless Hunger"},
                                {"name": "Emrakul, the Aeons Torn"}]
    scenario["expect_attack_defender_menu"] = 2
    fixture.write_text(json.dumps(scenario))
    result = subprocess.run([str(binary), "--scenario", str(fixture)], cwd=root,
                            capture_output=True, text=True)
    assert result.returncode == 0, result.stdout + result.stderr
    first, last = result.stdout.index("["), result.stdout.rindex("]")
    decisions = json.loads(result.stdout[first:last + 1])
    assert len(decisions) == 2
    numbers = set()
    for decision in decisions:
        assert decision["type"] == "attack_defender"
        number = decision["attacker_number"]
        assert number > 0
        numbers.add(number)
        assert [option["index"] for option in decision["options"]] == [0, 1]
        assert [option["defender_head"] for option in decision["options"]] == [1, 2]
        for option in decision["options"]:
            assert f"#{number}" in option["label"]
            assert f'head {option["defender_head"]}' in option["label"]
    assert len(numbers) == 2
    print("combat defender engine protocol: exact physical attackers and both defending heads PASS")
