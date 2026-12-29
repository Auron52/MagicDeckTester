#!/usr/bin/env python3
"""Engine-free provider-policy exit-status checks: python3 test/test_verify_deck_provider_policy.py."""
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("verify_deck", ROOT / "scripts/verify_deck.py")
verify_deck = importlib.util.module_from_spec(spec)
spec.loader.exec_module(verify_deck)


class ProviderPolicyExitTests(unittest.TestCase):
    def check_gate(self, rc, stdout, stderr, expected):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            deck = root / "Example.cod"
            profile = root / "Example.profile.json"
            with patch.object(verify_deck, "ROOT", root), \
                 patch.object(verify_deck.os.path, "exists", return_value=True), \
                 patch.object(verify_deck, "run", return_value=(rc, stdout, stderr)) as run:
                gate = verify_deck.gate_provider_policy(deck, profile)
            self.assertEqual(gate.status, expected)
            self.assertTrue(gate.blocking)
            self.assertEqual(gate.name, "provider_policy")
            manifest = root / "logs/verify_deck/Example.provider_policy.manifest.json"
            run.assert_called_once_with([verify_deck.BIN, "--batch", str(manifest)])
            self.assertEqual(json.loads(manifest.read_text()), {"jobs": [{
                "name": "Example", "deck": str(deck), "games": 1, "seed": 1,
                "depth": 1, "budget_ms": 10, "ignore_play_profile": True,
                "profile": str(profile)}]})
            if rc:
                self.assertIn("exit " + str(rc), gate.summary)
                self.assertEqual(gate.findings, [])
            return gate

    def test_nonzero_after_play_header_is_error(self):
        self.check_gate(9, "[play] Example provider=Example\n", "native failure", verify_deck.ERROR)

    def test_nonzero_with_red_flag_is_error(self):
        self.check_gate(7, "[play] Example provider=Example\n",
                        "[provider-required] RED-FLAG Example provider=Example: Example Card [policy] -- missing\n",
                        verify_deck.ERROR)

    def test_success_without_expected_policy_flag_passes(self):
        self.check_gate(0, "[play] Example provider=Example\n", "", verify_deck.PASS)

    def test_success_with_expected_policy_flag_fails(self):
        gate = self.check_gate(0, "[play] Example provider=Example\n",
                               "[provider-required] RED-FLAG Example provider=Example: Example Card [policy] -- missing\n",
                               verify_deck.FAIL)
        self.assertEqual(gate.findings[0][0], "provider_policy:Example Card")


if __name__ == "__main__":
    unittest.main()
