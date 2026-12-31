#!/usr/bin/env python3
"""Engine-free provider-audit native exit regression checks."""
import contextlib
import importlib.util
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import types
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
# Module loading must not resolve/run a real engine or depend on local PGO state.
engine_bin = types.ModuleType("engine_bin")
engine_bin.engine_bin = lambda name: "/fixture/mtg"
deck_registry = types.ModuleType("deck_registry")
deck_registry.goldfish_enabled = lambda path: True
spec = importlib.util.spec_from_file_location("provider_audit", ROOT / "scripts/provider_audit.py")
provider_audit = importlib.util.module_from_spec(spec)
with patch.dict(sys.modules, engine_bin=engine_bin, deck_registry=deck_registry):
    spec.loader.exec_module(provider_audit)


class ProviderAuditExitTests(unittest.TestCase):
    def check_audit(self, rc, stdout, stderr, expected):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            header = root / "src/ai/DecisionProviders.h"
            header.parent.mkdir(parents=True)
            header.write_text("class ExampleProvider : public DeckProvider\n{\nCertStance Certificate() const override { return { CertState::Implemented }; }\n};\n")
            deck = str(root / "Example.cod")
            output, errors = io.StringIO(), io.StringIO()
            with patch.object(provider_audit, "ROOT", str(root)), \
                 patch.object(provider_audit.os.path, "exists", return_value=True), \
                 patch.object(provider_audit, "discover", return_value=([("Example", deck, None)], [])), \
                 patch.object(provider_audit.subprocess, "run", return_value=subprocess.CompletedProcess([], rc, stdout, stderr)) as run, \
                 patch.object(sys, "argv", ["provider_audit.py", "--check"]), \
                 contextlib.redirect_stdout(output), contextlib.redirect_stderr(errors):
                result = provider_audit.main()
            self.assertEqual(result, expected)
            manifest = root / "logs/provider_audit.manifest.json"
            run.assert_called_once_with([provider_audit.BIN, "--batch", str(manifest)], capture_output=True, text=True, cwd=str(root))
            self.assertEqual(json.loads(manifest.read_text()), {"jobs": [{"name": "Example", "deck": deck,
                "games": 1, "seed": 1, "depth": 1, "budget_ms": 10, "ignore_play_profile": True}]})
            if rc:
                self.assertIn("exit " + str(rc), errors.getvalue())
                self.assertNotIn("cert=", output.getvalue())
            return output.getvalue()

    def test_nonzero_after_provider_header_returns_error(self):
        self.check_audit(9, "[play] Example provider=Example\n", "native failure", 2)

    def test_nonzero_with_red_flag_returns_error(self):
        self.check_audit(7, "[play] Example provider=Example\n",
                         "[provider-required] RED-FLAG Example provider=Example: Card [policy] -- missing\n", 2)

    def test_successful_routing_unchanged(self):
        self.assertIn("cert=Implemented", self.check_audit(0, "[play] Example provider=Example\n", "", 0))

    def test_successful_missing_policy_remains_failure(self):
        self.check_audit(0, "[play] Example provider=Example\n",
                         "[provider-required] RED-FLAG Example provider=Example: Card [policy] -- missing\n", 1)


if __name__ == "__main__":
    unittest.main()
