#!/usr/bin/env python3
"""Protocol progress guard tests; no engine game or runtime-gate claim.

Run: python3 -m unittest discover -s scripts -p test_play_invariants.py
"""
import json
import unittest
from unittest.mock import patch

import play_invariants as check


def activation(count=512, source="Frenetic Efreet", **overrides):
    return {"card": source, "activate": True, "x": count, **overrides}


def menu(actions, **overrides):
    return {"type": "main_phase", "turn": 1, "phase": 1,
            "plans": [{"index": 0, "summary": "queue flips", "actions": actions}],
            **overrides}


def flip(**overrides):
    return {"type": "dig", "turn": 1, "role": "coin_flip_keep",
            "source": "Frenetic Efreet", "heuristic_default": 0, **overrides}


class ProgressBudgetTests(unittest.TestCase):
    def drive(self, decisions):
        def invoke(deck, profile, seed, gi, max_turns, reveal, choices):
            index = len(choices)
            if index == len(decisions):
                return 0, check.R_START + '{"win":true}' + check.R_END
            block = {"decision_index": index, **decisions[index]}
            return 70, check.D_START + json.dumps(block) + check.D_END
        with patch.object(check, "invoke", side_effect=invoke):
            return check.drive_game("unused", None, 7002, 1, 8, 6)

    def test_selected_512_flip_batch_reaches_result(self):
        result = self.drive([menu([activation()])] + [flip()] * 512)
        self.assertEqual(result["flags"], [])
        self.assertIsNotNone(result["result"])
        self.assertEqual((result["decisions"], result["ordinary_decisions"],
                          result["batch_decisions"]), (513, 1, 512))

    def test_prompts_beyond_selected_batch_still_hit_guard(self):
        result = self.drive([menu([activation()])] + [flip()] * (512 + check.DECISION_CAP))
        self.assertIsNone(result["result"])
        self.assertEqual(result["ordinary_decisions"], check.DECISION_CAP)
        self.assertEqual(result["batch_decisions"], 512)
        self.assertTrue(any("runaway?" in f for f in result["flags"]))

    def test_source_turn_role_and_decision_type_must_match(self):
        for change in ({"source": "Other source"}, {"turn": 2},
                       {"role": "other"}, {"type": "target"}):
            with self.subTest(change=change):
                result = self.drive([menu([activation()])] + [flip(**change)] * check.DECISION_CAP)
                self.assertEqual(result["batch_decisions"], 0)
                self.assertIsNone(result["result"])

    def test_only_chosen_activation_count_credits(self):
        for action in (activation(activate=False), activation(source="Fiery Gambit"),
                       activation(0), activation(-1), activation(True), activation("512")):
            with self.subTest(action=action):
                self.assertEqual(check.selected_coin_batch(menu([action]), [0]), {})
        dec = menu([], plans=[{"index": 0, "actions": []},
                             {"index": 1, "actions": [activation()]}])
        self.assertEqual(check.selected_coin_batch(dec, [0]), {})
        self.assertEqual(check.selected_coin_batch(dec, [-1]), {})
        self.assertEqual(check.selected_coin_batch(dec, [7]), {})

    def test_repeated_menu_pass_clears_unused_credits(self):
        dec = menu([activation()])
        result = self.drive([dec, dec] + [flip()] * check.DECISION_CAP)
        self.assertEqual(result["batch_decisions"], 0)
        self.assertIsNone(result["result"])
        self.assertTrue(any("driver passed" in a for a in result["advisories"]))

    def test_next_main_phase_replaces_unused_credits(self):
        result = self.drive([menu([activation()]), menu([], phase=2)]
                            + [flip()] * check.DECISION_CAP)
        self.assertEqual(result["batch_decisions"], 0)
        self.assertIsNone(result["result"])

    def test_multiple_physical_sources_sum_but_remain_finite(self):
        result = self.drive([menu([activation(256), activation(256)])] + [flip()] * 512)
        self.assertEqual(result["flags"], [])
        self.assertEqual(result["batch_decisions"], 512)

    def test_ordinary_decision_boundary(self):
        result = self.drive([flip()] * check.DECISION_CAP)
        self.assertEqual(result["flags"], [])
        self.assertEqual(result["ordinary_decisions"], check.DECISION_CAP)
        self.assertEqual(result["batch_decisions"], 0)


if __name__ == "__main__":
    unittest.main()
