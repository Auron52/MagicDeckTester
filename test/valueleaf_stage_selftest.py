#!/usr/bin/env python3
"""Exercise valueleaf.sh's real phase-B staging code without training or games."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SCRIPT = (ROOT / "scripts/valueleaf.sh").read_text()
ANCHOR = SCRIPT.index("live, raw, out, commit, n, rows = sys.argv[1]")
STAGING = SCRIPT[SCRIPT.rfind("import json, os, sys", 0, ANCHOR):SCRIPT.index("\nPY", ANCHOR)]
GEN = {"mull_gen_depth": 1, "mull_gen_budget_ms": 3, "expected_buckets": 24}


class ValueleafStageTests(unittest.TestCase):
    def stage(self, live=None, profile=None, model_featurizer=1):
        with tempfile.TemporaryDirectory(prefix="valueleaf-stage-") as directory:
            base = Path(directory)
            live_path = base / "Deck.value.json"
            if live is not None:
                live_path.write_text(json.dumps(live))
            if profile is not None:
                (base / "Deck.profile.json").write_text(json.dumps(profile))
            raw = base / "trained.json"
            raw.write_text(json.dumps({"eval_model": {"featurizer": model_featurizer, "fixture": [1, 2, 3]}}))
            rows = base / "Deck.rows"
            rows.write_text("# label:featurizer=1\n")
            out = base / "staged.json"
            result = subprocess.run(
                [sys.executable, "-c", STAGING, str(live_path), str(raw), str(out), "fixture-commit", "1000", str(rows)],
                cwd=ROOT, capture_output=True, text=True, check=False,
            )
            if live is not None:
                self.assertEqual(json.loads(live_path.read_text()), live)
            return result, json.loads(out.read_text()) if out.exists() else None

    def success(self, *args, **kwargs):
        result, staged = self.stage(*args, **kwargs)
        self.assertEqual(result.returncode, 0, result.stderr)
        return staged

    def test_first_leaf_carries_generation_contract_without_enabling_play(self):
        staged = self.success(profile={"value_play": dict(GEN, enabled=True, target_depth=7, budget_ms=80)})
        self.assertEqual(staged["value_play"], GEN)
        self.assertEqual(staged["provenance"]["regenerated_commit"], "fixture-commit")

    def test_regeneration_keeps_live_settings_and_table_and_fills_missing_metadata(self):
        live = {
            "value_play": {"enabled": True, "target_depth": 6, "budget_ms": 40,
                           "mull_gen_depth": 2, "expected_buckets": 20, "emul_r": 120},
            "value_leaf_table": {"fixture": [4, 5]}, "eval_model": {"old": True},
        }
        staged = self.success(live, {"value_play": GEN})
        self.assertEqual(staged["value_play"], dict(live["value_play"], mull_gen_budget_ms=3))
        self.assertEqual(staged["value_leaf_table"], live["value_leaf_table"])
        self.assertEqual(staged["eval_model"], {"featurizer": 1, "fixture": [1, 2, 3]})

    def test_absent_profile_does_not_create_play_block(self):
        self.assertNotIn("value_play", self.success())

    def test_profile_play_settings_alone_do_not_create_play_block(self):
        self.assertNotIn("value_play", self.success(profile={"value_play": {"enabled": True, "target_depth": 7}}))

    def test_null_live_play_block_receives_generation_metadata(self):
        self.assertEqual(self.success({"value_play": None}, {"value_play": GEN})["value_play"], GEN)

    def test_featurizer_mismatch_rejects_before_staging(self):
        result, staged = self.stage(profile={"value_play": GEN}, model_featurizer=2)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("featurizer mismatch", result.stderr)
        self.assertIsNone(staged)


if __name__ == "__main__":
    unittest.main()
