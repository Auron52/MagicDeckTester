#!/usr/bin/env python3
"""Pure loyalty target mapping checks; no deck files, network, audit CLI or engine.

Run: python3 test/test_audit_viewer_loyalty_targets.py
AUDIT_UNDER_TEST optionally selects an original file for regression demonstration.
"""
import importlib.util
import os
from pathlib import Path
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
AUDIT_PATH = Path(os.environ.get("AUDIT_UNDER_TEST", ROOT / "scripts/audit_viewer_decisions.py"))
spec = importlib.util.spec_from_file_location("audit_viewer_decisions", AUDIT_PATH)
audit = importlib.util.module_from_spec(spec)
spec.loader.exec_module(audit)


class LoyaltyTargetMappingTests(unittest.TestCase):
    def setUp(self):
        for name in ("run", "Popen"):
            guard = patch.object(audit.subprocess, name,
                                 side_effect=AssertionError("pure audit test attempted subprocess"))
            guard.start()
            self.addCleanup(guard.stop)

    @staticmethod
    def loyalty_card(*effects):
        return {"parameters": {"loyalty_abilities": [{"effect": effect} for effect in effects]}}

    def test_oko_target_is_expected_and_modeled(self):
        card = self.loyalty_card("food_token", "elk_transform")
        card.update(name="Oko, Thief of Crowns", oracle_text="+1: Target artifact or creature.")
        expected, _ = audit.expected_for_card(card)
        self.assertIn("target", expected)
        self.assertIn("target", audit.modeled_tokens(card))
        self.assertEqual(audit.oracle_advisories(card), [])

    def test_food_only_loyalty_has_no_target(self):
        card = self.loyalty_card("food_token")
        expected, _ = audit.expected_for_card(card)
        self.assertNotIn("target", expected)
        self.assertNotIn("target", audit.modeled_tokens(card))

    def test_nonloyalty_card_has_no_spurious_target(self):
        for card in ({"name": "Plain card"}, {"parameters": {}}, self.loyalty_card()):
            with self.subTest(card=card):
                expected, _ = audit.expected_for_card(card)
                self.assertNotIn("target", expected)
                self.assertNotIn("target", audit.modeled_tokens(card))

    def test_existing_target_effects_still_match_both_sets(self):
        for effect in ("damage_target_creature", "damage_any_target", "untap_own_mana_permanent"):
            with self.subTest(effect=effect):
                card = self.loyalty_card(effect)
                expected, _ = audit.expected_for_card(card)
                self.assertIn("target", expected)
                self.assertIn("target", audit.modeled_tokens(card))


if __name__ == "__main__":
    unittest.main()
