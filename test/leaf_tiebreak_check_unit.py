#!/usr/bin/env python3
"""No engine required: a partial pooled sample must never support a verdict."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
import leaf_tiebreak_check as check


class CompleteSampleTests(unittest.TestCase):
    decks = [("Deck with spaces", "deck.cod", "deck.profile.json"),
             ("snake_case", "other.cod", "other.profile.json")]
    seeds = [1000000, 1100000]
    cells = [(None, None), (3, 10)]

    def sample(self):
        return {(stem, arm, "play" if depth is None else f"d{depth}", f"s{seed}"):
                {gi: (-1 if gi == 2 else 5 + (arm == "base")) for gi in range(3)}
                for stem, _deck, _profile in self.decks
                for arm in ("base", "leaf") for depth, _budget in self.cells for seed in self.seeds}

    def validate(self, rows):
        check.validate_results(rows, self.decks, self.seeds, 3, self.cells)

    def test_complete_multideck_sample_preserves_pairing_and_loss_score(self):
        rows = self.sample()
        self.validate(rows)
        self.assertEqual(check.compare(rows, "Deck with spaces", self.seeds, self.cells),
                         (-8, 0, 8, 12))

    def test_missing_whole_job_is_rejected(self):
        rows = self.sample()
        del rows[next(iter(rows))]
        with self.assertRaisesRegex(ValueError, "missing or extra jobs"):
            self.validate(rows)

    def test_missing_and_substituted_game_are_rejected(self):
        for replacement in (None, 17):
            with self.subTest(replacement=replacement):
                rows = self.sample()
                first = rows[next(iter(rows))]
                del first[0]
                if replacement is not None:
                    first[replacement] = 5
                with self.assertRaisesRegex(ValueError, "missing or extra games"):
                    self.validate(rows)

    def test_duplicate_streamed_result_is_rejected(self):
        line = "[win] job=Deck with spaces~base~play~s1000000 gi=0 wt=5\n"
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "out.txt"
            path.write_text(line + line)
            with self.assertRaisesRegex(ValueError, "duplicate game result"):
                check.parse(path)

    def test_complete_stream_with_spaces_and_negative_win_turns(self):
        expected = self.sample()
        lines = [f"[win] job={'~'.join(key)} gi={gi} wt={wt}\n"
                 for key, rows in expected.items() for gi, wt in rows.items()]
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "out.txt"
            path.write_text("unrelated diagnostics\n" + "".join(reversed(lines)))
            parsed = check.parse(path)
        self.validate(parsed)
        self.assertEqual(parsed, expected)

    def test_empty_sample_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "empty sample"):
            check.validate_results({}, self.decks, [], 3, self.cells)

    def test_damaged_win_turn_token_cannot_support_complete_verdict(self):
        rows = self.sample()
        lines = [f"[win] job={'~'.join(key)} gi={gi} wt={wt}\n"
                 for key, outcomes in rows.items() for gi, wt in outcomes.items()]
        for suffix in ("junk", ".5"):
            with self.subTest(suffix=suffix), tempfile.TemporaryDirectory() as folder:
                path = Path(folder) / "out.txt"
                path.write_text(lines[0].rstrip() + suffix + "\n" + "".join(lines[1:]))
                with self.assertRaisesRegex(ValueError, "missing or extra games"):
                    self.validate(check.parse(path))

    def test_abandoned_and_out_of_horizon_results_are_rejected(self):
        for invalid in (-2147483648, 0, 9):
            with self.subTest(win_turn=invalid):
                rows = self.sample()
                rows[next(iter(rows))][0] = invalid
                with self.assertRaisesRegex(ValueError, "abandoned or invalid win turn"):
                    self.validate(rows)


if __name__ == "__main__":
    unittest.main()
