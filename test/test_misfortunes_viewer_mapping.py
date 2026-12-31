"""Draft: run with Python unittest after ROOT integrates the modeled-token change. No engine required."""
import importlib.util
from pathlib import Path
import unittest

class MisfortunesMapping(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        path = Path(__file__).resolve().parents[1] / "scripts/audit_viewer_decisions.py"
        spec = importlib.util.spec_from_file_location("viewer_audit_misfortunes", path)
        cls.audit = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(cls.audit)

    def test_upkeep_search_is_modeled(self):
        card = {"name": "Curse of Misfortunes", "oracle_text": "You may search your library for a Curse card, then shuffle.",
                "parameters": {"upkeep_curse_tutor": True}}
        self.assertIn("search", self.audit.modeled_tokens(card))
        self.assertFalse(any(token == "search" for token, *_ in self.audit.oracle_advisories(card)))

    def test_unimplemented_search_still_warns(self):
        card = {"oracle_text": "Search your library for a Curse card, then shuffle.", "parameters": {}}
        self.assertTrue(any(token == "search" for token, *_ in self.audit.oracle_advisories(card)))

if __name__ == "__main__":
    unittest.main()
