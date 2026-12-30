import contextlib
import importlib.util
import io
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("suite_gate", ROOT / "scripts/suite_gate.py")
suite_gate = importlib.util.module_from_spec(spec)
spec.loader.exec_module(suite_gate)


def _job(games, ms, bottom_ms=0, units=0, bottom_units=0):
    return {"games": games, "ms": ms, "units": units, "bottom_ms": bottom_ms, "bottom_units": bottom_units}


def _deck(d, stem, value_play=None, where="value"):
    """A throwaway deck folder: decklist + profile (+ a value sidecar) carrying `value_play`."""
    os.makedirs(d, exist_ok=True)
    deck = os.path.join(d, f"{stem}.cod")
    with open(deck, "w"):
        pass
    prof = os.path.join(d, f"{stem}.profile.json")
    json.dump({"value_play": value_play} if (value_play and where == "profile") else {}, open(prof, "w"))
    if value_play and where == "value":
        json.dump({"value_play": value_play}, open(os.path.join(d, f"{stem}.value.json"), "w"))
    return deck, prof


class ShippedPlaySettingTests(unittest.TestCase):
    def test_value_sidecar_then_profile_then_builtin_default(self):
        with tempfile.TemporaryDirectory() as t:
            _d, p = _deck(os.path.join(t, "a"), "A", {"enabled": True, "target_depth": 6, "budget_ms": 14})
            self.assertEqual(suite_gate.shipped_play(p), (6, 14, True))
            _d, p = _deck(os.path.join(t, "b"), "B", {"enabled": True, "target_depth": 7, "budget_ms": 60},
                          where="profile")
            self.assertEqual(suite_gate.shipped_play(p), (7, 60, True))
            _d, p = _deck(os.path.join(t, "c"), "C")                       # no value_play block at all
            self.assertEqual(suite_gate.shipped_play(p), (5, 20, False))
            _d, p = _deck(os.path.join(t, "d"), "D", {"enabled": False, "target_depth": 6, "budget_ms": 40})
            self.assertEqual(suite_gate.shipped_play(p), (5, 20, False))   # a recommendation does not ship

    def test_hinata_ships_d5_b30(self):
        prof = suite_gate.profile_for(str(ROOT / "decks/Hinata/Hinata.cod"), "hinata")
        self.assertEqual(suite_gate.shipped_play(prof)[:2], (5, 30))


class TierMeasureTests(unittest.TestCase):
    CASES = [
        ("sample", 0, 2002, 1000, 0),
        ("sample", 3, 2002, 5, 10),
        ("sample", 5, 2002, 10, 14),
        ("sample", 5, 3003, 30, 14),
        ("sample", 5, 4004, 4, 20),       # a play row OFF the shipped budget: reported, never gated
        ("sample", 5, 30021, 1, 0),       # unbudgeted backstop: never gated
        ("sample2hg", 5, 2002, 5, 14),    # 2HG: reported, never gated
    ]

    def _measure(self, jobs, play=(6, 14, True), err=None):
        with patch.object(suite_gate, "_cases", return_value=self.CASES), \
             patch.object(suite_gate, "parse_batch_log", return_value=jobs), \
             patch.object(suite_gate, "shipped_play", return_value=play), \
             patch.object(suite_gate, "parse_play_lines", return_value=err or {}), \
             patch.object(suite_gate, "has_both_artifacts", return_value=(False, False)):
            return suite_gate.measure("unused", "sample", run=False)

    def test_gated_figure_is_the_play_rows_at_the_shipped_setting_minus_bottoming(self):
        jobs = {
            "sample_regression_d0_s2002": _job(1000, 50, units=0),
            "sample_regression_d3_s2002": _job(5, 750, 250, units=5000, bottom_units=1000),
            "sample_regression_d5_s2002": _job(10, 1000, 400, units=10000, bottom_units=4000),
            "sample_regression_d5_s3003": _job(30, 6000, 4600, units=60000, bottom_units=46000),
            "sample_regression_d5_s4004": _job(4, 99999, 0, units=999999),
            "sample_regression_d5_s30021": _job(1, 100000, 0, units=9999999),
            "sample2hg_regression_d5_s2002": _job(5, 50000, 0, units=500000),
        }
        e = self._measure(jobs)
        # play rows pool their seeds: (70000 - 50000) units / 40 games; (7000 - 5000) ms / 40 games
        self.assertEqual(e["cost_per_game_units"], 500.0)
        self.assertEqual(e["cost_per_game_ms"], 50.0)
        self.assertEqual(e["play"], {"depth": 6, "budget_ms": 14, "value_play": True})
        self.assertEqual(e["play_shape"], "sample_regression_play_d6_b14")
        self.assertEqual(e["d3b10_units_per_game"], 800.0)                 # (5000 - 1000) / 5
        self.assertEqual(e["d3b10_ms_per_game"], 100.0)
        self.assertIn("sample_regression_play_d6_b20", e["shapes"])        # off-setting row: in the table only
        self.assertIn("sample2hg_regression_play_d6_b14", e["shapes"])
        self.assertNotIn("sample_regression_play_d6_b0", e["shapes"])
        self.assertEqual(e["shapes"]["sample_regression_play_d6_b14"]["ms_per_game"], 175.0)   # with bottoming
        self.assertEqual(e["cost_metric"], suite_gate.COST_METRIC)
        self.assertEqual(e["total_core_ms"], sum(j["ms"] for j in jobs.values()))

    def test_no_value_play_block_means_d5_b20_rows_are_the_play_rows(self):
        jobs = {"sample_regression_d5_s2002": _job(10, 1000, units=10000),
                "sample_regression_d5_s4004": _job(4, 800, units=4000)}
        e = self._measure(jobs, play=(5, 20, False))
        self.assertEqual(e["play_shape"], "sample_regression_play_d5_b20")
        self.assertEqual(e["cost_per_game_units"], 1000.0)

    def test_a_line_without_bottom_fields_is_refused_not_read_as_zero(self):
        jobs = {"sample_regression_d5_s2002": {"games": 10, "ms": 1000, "units": 1,
                                               "bottom_ms": None, "bottom_units": None}}
        with self.assertRaises(SystemExit):
            self._measure(jobs)

    def test_a_play_row_that_ran_at_another_setting_is_refused(self):
        jobs = {"sample_regression_d5_s2002": _job(10, 1000, units=10000)}
        with self.assertRaises(SystemExit):
            self._measure(jobs, err={"sample_regression_d5_s2002": (5, 14)})   # ran d5, deck ships d6
        e = self._measure(jobs, err={"sample_regression_d5_s2002": (6, 14)})
        self.assertEqual(e["cost_per_game_units"], 1000.0)


class VerdictTests(unittest.TestCase):
    def _ent(self, u, ms, depth=5, budget=20, sidecar=False, d3=None, cpu=None):
        return {"play": {"depth": depth, "budget_ms": budget, "value_play": False}, "cost_per_game_units": u,
                "cost_per_game_ms": ms, "cost_per_game_cpu_ms": cpu, "d3b10_units_per_game": d3,
                "d3b10_ms_per_game": d3, "value_sidecar": sidecar, "shapes": {}}

    def _verdict(self, cand, ref, **kw):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            rc = suite_gate.verdict("cand", cand, "hinata", ref, **kw)
        return rc, out.getvalue()

    def test_constants_are_the_users(self):
        self.assertEqual(suite_gate.MULTIPLE, 0.65)
        self.assertEqual(suite_gate.TIME_REMEASURE, 0.8)       # USER 2026-12-28: "like 0.8 or 0.9"
        self.assertEqual(suite_gate.TIME_FAIL, 1.0)            # USER 2026-12-28: "still be faster than Hinata"
        self.assertNotIn(suite_gate.EXIT_SANITY, (0, suite_gate.EXIT_FAIL))

    def test_default_gates_wall_and_a_pass_is_final(self):
        ref = self._ent(100000, 2000.0, budget=30, sidecar=True, d3=50000, cpu=2000.0)
        rc, out = self._verdict(self._ent(90000, 1300.0, d3=10000, cpu=1300.0), ref)   # units 0.9x, wall 0.65x
        self.assertEqual(rc, 0)
        self.assertIn("limit 0.65x on WALL ms", out)
        self.assertIn("FINAL", out)
        self.assertIn("0.900x", out)                           # units reported beside, never gated
        self.assertIn("0.200x", out)                           # d3 b10 secondary
        self.assertIn("units-are-not-shape-neutral", out)      # sidecar mismatch note
        self.assertNotIn("SANITY", out)
        rc, out = self._verdict(self._ent(10000, 1301.0), ref)                         # units 0.1x, wall 0.6505x
        self.assertEqual(rc, suite_gate.EXIT_FAIL)
        self.assertIn("over the 0.65x bar", out)

    def test_default_never_returns_the_sanity_code(self):
        ref = self._ent(100000, 2000.0, budget=30, cpu=2000.0)
        rc, _ = self._verdict(self._ent(10000, 1200.0, cpu=1900.0), ref)              # wall 0.6x, cpu 0.95x
        self.assertEqual(rc, 0)

    def test_default_notes_a_busy_box_and_points_at_contended(self):
        ref = dict(self._ent(100000, 2000.0, budget=30, cpu=2000.0), play_wall_per_cpu=1.0)
        cand = dict(self._ent(60000, 1000.0, cpu=800.0), play_wall_per_cpu=1.25)
        rc, out = self._verdict(cand, ref)
        self.assertEqual(rc, 0)                                # the NOTE never changes the verdict
        self.assertIn("NOT quiet", out)
        self.assertIn("--contended", out)

    def test_contended_units_are_gated_and_all_ratios_print(self):
        ref = self._ent(100000, 2000.0, budget=30, sidecar=True, d3=50000, cpu=1800.0)
        rc, out = self._verdict(self._ent(65000, 1000.0, d3=10000, cpu=900.0), ref, contended=True)
        self.assertEqual(rc, 0)                                # 0.650x units, 0.500x cpu: pass
        self.assertIn("0.650x", out)
        self.assertIn("0.500x", out)                           # wall and cpu reported beside
        self.assertIn("0.200x", out)                           # d3 b10 secondary
        self.assertIn("units-are-not-shape-neutral", out)      # sidecar mismatch note
        self.assertIn("limit 0.65x on UNITS", out)
        rc, out = self._verdict(self._ent(65001, 100.0, cpu=90.0), ref, contended=True)
        self.assertEqual(rc, suite_gate.EXIT_FAIL)
        self.assertIn("over the 0.65x bar", out)

    def test_contended_time_between_065_and_08_just_prints(self):
        ref = self._ent(100000, 2000.0, budget=30, cpu=2000.0)
        rc, out = self._verdict(self._ent(60000, 1500.0, cpu=1500.0), ref, contended=True)   # 0.75x time
        self.assertEqual(rc, 0)
        self.assertIn("0.750x", out)
        self.assertNotIn("SANITY:", out)

    def test_contended_time_at_or_over_08_is_the_sanity_flag_not_a_pass(self):
        ref = self._ent(100000, 2000.0, budget=30, cpu=2000.0)
        rc, out = self._verdict(self._ent(60000, 1000.0, cpu=1600.0), ref, contended=True)   # units pass, cpu 0.8x
        self.assertEqual(rc, suite_gate.EXIT_SANITY)
        self.assertIn("SANITY: time ratio 0.800x (cpu) above 0.8x -- re-measure", out)
        self.assertNotIn("VERDICT: PASS", out)

    def test_contended_time_at_or_over_1_fails_whatever_units_say(self):
        ref = self._ent(100000, 2000.0, budget=30, cpu=2000.0)
        rc, out = self._verdict(self._ent(10000, 1000.0, cpu=2000.0), ref, contended=True)   # 0.1x units, 1.0x cpu
        self.assertEqual(rc, suite_gate.EXIT_FAIL)
        self.assertIn("time ratio >= 1.0x: slower than Hinata in real time", out)

    def test_contended_cpu_is_the_time_currency_and_wall_the_fallback(self):
        ref = self._ent(100000, 2000.0, budget=30, cpu=2000.0)
        rc, _ = self._verdict(self._ent(60000, 2400.0, cpu=1000.0), ref, contended=True)     # wall 1.2x, cpu 0.5x
        self.assertEqual(rc, 0)
        rc, out = self._verdict(self._ent(60000, 2400.0), ref, contended=True)               # no cpu: wall
        self.assertEqual(rc, suite_gate.EXIT_FAIL)
        self.assertIn("uses WALL ms", out)

    def test_a_cached_reference_is_flagged_and_the_wall_default_refuses_it(self):
        ref = self._ent(100000, 2000.0, budget=30, cpu=2000.0)
        rc, out = self._verdict(self._ent(60000, 1000.0, cpu=1000.0), ref, cached=True, contended=True)
        self.assertEqual(rc, 0)
        self.assertIn("NOT pooled", out)
        rc, out = self._verdict(self._ent(60000, 1000.0, cpu=1000.0), ref, cached=True)
        self.assertEqual(rc, 2)
        self.assertIn("NOT MEASURED", out)

    def test_no_play_row_is_not_measured_rather_than_a_pass(self):
        rc, out = self._verdict(self._ent(None, None), self._ent(100000, 2000.0, budget=30))
        self.assertEqual(rc, 2)
        self.assertIn("NOT MEASURED", out)


class ProbeTests(unittest.TestCase):
    def test_probe_rejects_a_relative_deck_from_another_checkout(self):
        with tempfile.TemporaryDirectory() as t:
            mp = os.path.join(t, "manifest.json")
            op = os.path.join(t, "out")
            with open(mp, "w") as f:
                json.dump({"jobs": [{"name": "lost", "deck": "decks/__suite_gate_missing__/Lost.cod"}]}, f)
            with open(op, "w") as f:
                f.write("lost: played=1 avg=5.0000 digest=00 ms=1 units=1 cpu=1 "
                        "bottom_msec=0 bottom_work=0\n")
            with contextlib.redirect_stderr(io.StringIO()) as err, self.assertRaises(SystemExit) as ex:
                suite_gate.validate_probe_manifest(op, mp)
            self.assertEqual(ex.exception.code, 2)
            self.assertIn("does not resolve", err.getvalue())

    def test_probe_rejects_an_unfinished_manifest_job(self):
        with tempfile.TemporaryDirectory() as t:
            deck, _ = _deck(os.path.join(t, "deck"), "Deck")
            mp = os.path.join(t, "manifest.json")
            op = os.path.join(t, "out")
            with open(mp, "w") as f:
                json.dump({"jobs": [{"name": "unfinished", "deck": deck}]}, f)
            open(op, "w").close()
            with contextlib.redirect_stderr(io.StringIO()) as err, self.assertRaises(SystemExit) as ex:
                suite_gate.validate_probe_manifest(op, mp)
            self.assertEqual(ex.exception.code, 2)
            self.assertIn("no finished result", err.getvalue())

    def test_probe_rows_are_classified_by_the_effective_setting(self):
        with tempfile.TemporaryDirectory() as t:
            cand, _p = _deck(os.path.join(t, "cand"), "Cand")                      # no block: d5 b20
            ref, _p = _deck(os.path.join(t, "ref"), "Ref", {"enabled": True, "target_depth": 5, "budget_ms": 30})
            man = {"jobs": [
                {"name": "c_play", "deck": cand, "games": 10, "seed": 1, "budget_ms": 20},
                {"name": "c_pin", "deck": cand, "games": 10, "seed": 2, "depth": 5, "budget_ms": 20},
                {"name": "c_d3", "deck": cand, "games": 5, "seed": 1, "depth": 3, "budget_ms": 10,
                 "ignore_play_profile": True},
                {"name": "c_2hg", "deck": cand, "games": 5, "seed": 1, "budget_ms": 20, "opponent_heads": 2},
                {"name": "r_play", "deck": ref, "games": 10, "seed": 1, "budget_ms": 30},
                {"name": "r_b20", "deck": ref, "games": 10, "seed": 1, "budget_ms": 20},
            ]}
            mp = os.path.join(t, "m.json")
            json.dump(man, open(mp, "w"))
            op = os.path.join(t, "out")
            with open(op, "w") as f:
                for name, g, ms, u, bu in (("c_play", 10, 5000, 60000, 20000), ("c_pin", 10, 5000, 40000, 0),
                                           ("c_d3", 5, 500, 5000, 0), ("c_2hg", 5, 99999, 999999, 0),
                                           ("r_play", 10, 20000, 100000, 0), ("r_b20", 10, 1, 1, 0)):
                    f.write(f"{name}: played={g} avg=5.0000 digest=00 ms={ms} units={u} cpu={ms} "
                            f"bottom_msec={ms // 10} bottom_work={bu} bottom_cpu_msec={ms // 5}\n")
            c = suite_gate.measure_probe(op, mp, cand, "cand")
            r = suite_gate.measure_probe(op, mp, ref, "ref")
        # candidate: c_play + c_pin (no enabled block, so a pinned d5 is the same play) -> (100000-20000)/20
        self.assertEqual(c["cost_per_game_units"], 4000.0)
        self.assertEqual(c["cost_per_game_cpu_ms"], 400.0)                      # (10000 - 2000) / 20
        self.assertEqual(c["play_wall_per_cpu"], 1.0)
        self.assertEqual(c["d3b10_units_per_game"], 1000.0)
        self.assertEqual(c["play"]["budget_ms"], 20)
        self.assertEqual(r["cost_per_game_units"], 10000.0)                    # r_b20 is off the shipped b30
        self.assertEqual(r["play_shape"], "ref_probe_play_d5_b30")


class BatchLineParseTests(unittest.TestCase):
    def test_parses_the_appended_bottom_fields_after_the_optional_turn_fields(self):
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, "out")
            with open(p, "w") as f:
                f.write("a_regression_d5_s2002: played=3 avg=5.0000 digest=00ff ms=900 units=300 cpu=880 "
                        "free_avg=0.3333 extra_avg=0.0000 bottom_msec=600 bottom_work=200\n")
                f.write("b_regression_d5_s2002: played=2 avg=5.0000 digest=00ff ms=10 units=4 cpu=9\n")
                f.write("c_regression_d5_s2002: played=3 avg=5.0000 digest=00ff ms=900 units=300 cpu=880 "
                        "bottom_msec=600 bottom_work=200 bottom_cpu_msec=550\n")
            jobs = suite_gate.parse_job_lines(p)
        self.assertEqual(jobs["a_regression_d5_s2002"],
                         {"games": 3, "ms": 900, "units": 300, "bottom_ms": 600, "bottom_units": 200,
                          "cpu": 880, "bottom_cpu": None})
        self.assertIsNone(jobs["b_regression_d5_s2002"]["bottom_ms"])
        self.assertEqual(jobs["c_regression_d5_s2002"]["bottom_cpu"], 550)
        self.assertEqual(jobs["c_regression_d5_s2002"]["bottom_ms"], 600)

    def test_an_older_line_without_bottom_cpu_falls_back_to_a_wall_estimate(self):
        shapes = suite_gate.pool_shapes([("s", "j", {"games": 2, "ms": 1000, "units": 10, "bottom_ms": 500,
                                                     "bottom_units": 0, "cpu": 800, "bottom_cpu": None})])
        self.assertNotIn("real_cpu_ms_per_game", shapes["s"])
        with patch.object(suite_gate, "pool_shapes", return_value=shapes):
            e = suite_gate.cost_entry([("play", "s", "j", None)], "k", "probe", (5, 20, False))
        self.assertIsNone(e["cost_per_game_cpu_ms"])
        self.assertEqual(e["cost_per_game_cpu_ms_est"], 200.0)                 # 800 * (1 - 500/1000) / 2

    def test_parses_resolved_play_lines(self):
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, "err")
            open(p, "w").write("[play] x_regression_d5_s2002 depth=6 budget=14ms source=value_play provider=P\n"
                               "noise\n")
            self.assertEqual(suite_gate.parse_play_lines(p), {"x_regression_d5_s2002": (6, 14)})
        self.assertEqual(suite_gate.parse_play_lines(None), {})


class CostCacheTests(unittest.TestCase):
    def test_entries_of_another_metric_are_dropped(self):
        with tempfile.TemporaryDirectory() as d:
            p = os.path.join(d, "cost.json")
            json.dump({"_metric": "old", "decks": {
                "old3x": {"cost_metric": "searched_depth_budget_pooled_seeds_v2", "cost_per_game_ms": 1.0},
                "draft": {"cost_metric": "searched_depth_budget_pooled_seeds_excl_bottom_v3",
                          "cost_per_game_ms": 1.5},
                "new": {"cost_metric": suite_gate.COST_METRIC, "cost_per_game_units": 2.0}}}, open(p, "w"))
            with patch.object(suite_gate, "COST_CACHE", p):
                cache = suite_gate.load_cache()
        self.assertEqual(sorted(cache["decks"]), ["new"])
        self.assertEqual(cache["_metric"], suite_gate.COST_METRIC)
        self.assertEqual(cache["_multiple"], 0.65)


if __name__ == "__main__":
    unittest.main()
