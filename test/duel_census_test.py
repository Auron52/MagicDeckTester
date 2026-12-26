#!/usr/bin/env python3
"""Tests of the duel census tier tools (docs/design/duel-census-tier.md): scripts/duel_census.py (the manifest, the
fingerprint, the comparison, the cost table), scripts/duel_census_triage.py (the first divergence, the packets, the
grouping / fan-out, the old-vs-new judge arms, the machine classification) and the census gate as a function
(scripts/verify_duel_small_set_census.check). Synthetic run directories only: no engine binary is run.

    python3 test/duel_census_test.py
"""
import json
import os
import re
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT / "scripts"))
import duel_census as dc  # noqa: E402
import duel_census_triage as tri  # noqa: E402
import verify_duel_small_set_census as vc  # noqa: E402


def spec():
    return dc.load_spec()


def duel_line(job, gi, a_seed, b_seed, winner, rnd, ad="aa", bd="bb", cpu=(1000, 2000)):
    a_play = int(a_seed % 2 == 0)
    parity = "forced" if a_seed % 2 == b_seed % 2 else "ok"
    return (f"[duel] job={job} gi={gi} a_seed={a_seed} b_seed={b_seed} a_play={a_play} parity={parity} winner={winner} "
            f"round={rnd} a_life=1 b_life=0 a_digest={ad} b_digest={bd} msgs=1 blocks=0 units=1 a_cpu_ms={cpu[0]} "
            f"b_cpu_ms={cpu[1]} a_rdigest=0 b_rdigest=0\n")


def fake_run(tmp, manifest, winners=None, traces=True):
    """A run dir the census gate accepts: batch.DONE rc=0, one [duel] line and three traces per job."""
    run = Path(tmp)
    (run / "trace").mkdir(parents=True, exist_ok=True)
    lines = []
    for j in manifest["jobs"]:
        w = (winners or {}).get(j["name"], "A")
        a_seed, b_seed, gi = j["seed"], j["duel"]["seed"], j["game_index"]
        lines.append(duel_line(j["name"], gi, a_seed, b_seed, w, 5))
        if traces:
            stem = run / "trace" / f"{j['name']}_gi{gi}"
            for side in ("A", "B"):
                Path(f"{stem}_{side}.json").write_text("{}")
            Path(f"{stem}_duel.json").write_text(json.dumps({
                "job": j["name"], "gi": gi, "result": {"winner": w},
                "sides": {"A": {"seed": a_seed, "onPlay": a_seed % 2 == 0},
                          "B": {"seed": b_seed, "onPlay": a_seed % 2 != 0}}, "steps": []}))
    (run / "batch.err").write_text("".join(lines))
    (run / "batch.DONE").write_text("rc=0 head=x\n")
    return run


class Manifest(unittest.TestCase):
    def test_shape(self):
        s = spec()
        m = dc.build_manifest(s)
        names = [j["name"] for j in m["jobs"]]
        self.assertEqual(len(names), len(set(names)))
        n_pairs = len(s["small_set"]) * (len(s["small_set"]) - 1)   # subjects == small set today
        self.assertEqual(len(names), n_pairs * s["deals"])
        by = {j["name"]: j for j in m["jobs"]}
        for j in m["jobs"]:
            a, b, d = dc.sides(j["name"])
            # each deck's own shuffle per deal, the same against every opponent
            self.assertEqual(j["seed"], dc.deck_seed(s, a, d))
            self.assertEqual(j["duel"]["seed"], dc.deck_seed(s, b, d))
            # forced parity: the seat swap is the play/draw swap on the same shuffles
            self.assertEqual(j["seed"] % 2, j["duel"]["seed"] % 2)
            sw = by[f"DCT__{b}__{a}__{d:02d}"]
            self.assertEqual((sw["seed"], sw["duel"]["seed"]), (j["duel"]["seed"], j["seed"]))
            self.assertEqual(sw["game_index"], j["game_index"])
            self.assertEqual(j["games"], 1)
            for k in j:
                self.assertFalse(k.endswith("_flags"), k)

    def test_play_draw_alternates_by_deal(self):
        s = spec()
        plays = {dc.deck_seed(s, "EE", d) % 2 for d in range(s["deals"])}
        self.assertEqual(plays, {0, 1})

    def test_subject_only_its_pairings(self):
        s = spec()
        s["decks"]["Ctl"] = {"slot": 99, "deck": "decks/X/X.cod", "profile": "decks/X/X.profile.json"}
        m = dc.build_manifest(s, subjects=["Ctl"])
        pairs = {dc.sides(j["name"])[:2] for j in m["jobs"]}
        self.assertEqual(pairs, {(x, y) for o in s["small_set"] for x, y in (("Ctl", o), (o, "Ctl"))})
        m2 = dc.build_manifest(s, subjects=["Ctl"], with_yardstick=True)
        self.assertIn(("EE", "Stompy"), {dc.sides(j["name"])[:2] for j in m2["jobs"]})

    def test_top_level_side_flags_refused(self):
        with self.assertRaises(ValueError):
            dc.check_job_flags({"name": "x", "b_flags": {"MTG_X": True}})
        dc.check_job_flags({"name": "x", "flags": {"MTG_X": True}, "duel": {"b_flags": {"MTG_X": True}}})

    def test_slots_unique_and_names(self):
        s = spec()
        bad = dict(s, decks=dict(s["decks"]))
        bad["decks"]["Stompy"] = dict(bad["decks"]["Stompy"], slot=0)
        with tempfile.NamedTemporaryFile("w", suffix=".json", delete=False) as f:
            json.dump(bad, f)
        try:
            with self.assertRaises(SystemExit):
                dc.load_spec(f.name)
        finally:
            os.unlink(f.name)


class Gate(unittest.TestCase):
    def test_tier_gate_passes_and_catches(self):
        s = spec()
        m = dc.build_manifest(s)
        with tempfile.TemporaryDirectory() as tmp:
            fake_run(tmp, m)
            errors, summary = dc.verify_run(s, m, tmp)
            self.assertEqual(errors, [], errors)
            self.assertIn("ordered_pairs=20", summary)
            # a missing result is caught
            err = Path(tmp) / "batch.err"
            err.write_text("".join(err.read_text().splitlines(True)[1:]))
            errors, _ = dc.verify_run(s, m, tmp)
            self.assertTrue(any("missing 1 results" in e for e in errors), errors)

    def test_legacy_census_cli_defaults_unchanged(self):
        # the five-deck CEN census: check() with defaults is the old gate
        self.assertEqual(vc.DECKS, {"EE", "Stompy", "Merfolk", "Cyclone", "MBurn"})
        self.assertTrue(vc.JOB.fullmatch("CEN__EE__Stompy__00"))


class Fingerprint(unittest.TestCase):
    def games(self):
        return {"DCT__EE__Stompy__00": {"winner": "A", "round": 5, "a_digest": "1", "b_digest": "2"},
                "DCT__Stompy__EE__00": {"winner": "B", "round": 6, "a_digest": "3", "b_digest": "4"}}

    def test_identical_is_ok(self):
        g = self.games()
        text, moved = dc.compare_text({"games": g}, {"games": json.loads(json.dumps(g))})
        self.assertEqual(moved, [])
        self.assertIn("OK", text)

    def test_digest_only_move_and_result_move(self):
        old = self.games()
        new = json.loads(json.dumps(old))
        new["DCT__EE__Stompy__00"]["b_digest"] = "9"            # play moved, result not
        new["DCT__Stompy__EE__00"]["winner"] = "A"              # EE (seat B) win -> loss
        text, moved = dc.compare_text({"games": old}, {"games": new})
        self.assertEqual(moved, ["DCT__EE__Stompy__00", "DCT__Stompy__EE__00"])
        self.assertIn("MOVED", text)
        self.assertIn("RESULT DCT__Stompy__EE__00 EE (B): W -> L", text)
        self.assertIn("play changed, result unchanged: 1", text)
        tr = dc.transitions(old, new, ["DCT__Stompy__EE__00"])
        ee = [t for t in tr if t["deck"] == "EE"][0]
        self.assertEqual((ee["old"], ee["new"]), ("W", "L"))

    def test_summary_digest_tracks_play(self):
        g = self.games()
        a = dc.summarise(g)
        g["DCT__EE__Stompy__00"]["a_digest"] = "x"
        self.assertNotEqual(a["EE__Stompy"]["digest"], dc.summarise(g)["EE__Stompy"]["digest"])
        self.assertEqual(a["Stompy__EE"]["digest"], dc.summarise(g)["Stompy__EE"]["digest"])


class Cost(unittest.TestCase):
    def test_ratio_against_yardstick(self):
        s = spec()
        cpu = {"DCT__EE__Stompy__00": 1000, "DCT__Stompy__EE__00": 3000,      # yardstick mean 2000
               "DCT__Cyclone__MBurn__00": 9000, "DCT__MBurn__Cyclone__00": 7000}
        t = dc.cost_table(s, cpu)
        self.assertEqual(t["yardstick_mean_cpu_ms"], 2000)
        self.assertEqual(t["decks"]["Cyclone"]["ratio"], 4.0)
        self.assertEqual(t["decks"]["EE"]["ratio"], 1.0)
        with self.assertRaises(SystemExit):
            dc.cost_table(s, {"DCT__Cyclone__MBurn__00": 1})


def step(rnd, actor, kind, card=None, why=None, boards=None, **action):
    s = {"round": rnd, "actor": actor, "active": actor, "phase": "MAIN_1", "kind": kind, "seq": 0}
    a = dict(action)
    if card:
        a["cardName"] = card
    if a:
        s["action"] = a
    if why:
        s["why"] = why
    if boards:
        s["boards"] = boards
    return s


class Divergence(unittest.TestCase):
    def traces(self):
        board = {"A": {"life": 20, "library": 50, "hand": [{"cardName": "Counterspell"}], "battlefield": []},
                 "B": {"life": 18, "library": 51, "hand": [], "battlefield": [{"cardName": "Forest"}]}}
        common = [step(1, "A", "PLAY_LAND", "Island", boards=board), step(1, "A", "END_TURN")]
        old = {"steps": common + [step(2, "B", "CAST_SPELL", "Rancor", why=["[fd] old reason"]),
                                  step(2, "B", "ATTACK")]}
        new = {"steps": [dict(x, seq=99, why=["volatile"]) for x in common]
                        + [step(2, "B", "CAST_SPELL", "Vines", why=["[fd] new reason"])]}
        return old, new

    def test_first_divergence_ignores_volatile(self):
        old, new = self.traces()
        self.assertEqual(tri.first_divergence(old["steps"], new["steps"]), 2)
        self.assertIsNone(tri.first_divergence(old["steps"], old["steps"]))
        self.assertEqual(tri.first_divergence(old["steps"][:3], old["steps"]), 3)   # a prefix

    def test_info_and_packet(self):
        old, new = self.traces()
        info = tri.divergence_info(old, new)
        self.assertEqual((info["actor"], info["card_old"], info["card_new"]), ("B", "Rancor", "Vines"))
        self.assertFalse(info["hidden_cause"])
        job = "DCT__EE__Stompy__03"
        p = tri.packet(job, {"winner": "B", "round": 5, "a_digest": "1", "b_digest": "2", "a_play": "0"},
                       {"winner": "A", "round": 7, "a_digest": "1", "b_digest": "3", "a_play": "0"}, info, old, new, 10)
        self.assertIn("made by B (Stompy)", p)
        self.assertIn("OLD: r2 B/B MAIN_1 CAST_SPELL Rancor", p)
        self.assertIn("NEW: r2 B/B MAIN_1 CAST_SPELL Vines", p)
        self.assertIn("hand: Counterspell", p)
        self.assertIn("[fd] new reason", p)
        self.assertIn("Stompy (B) W -> L", p)

    def test_draw_divergence_is_flagged_hidden(self):
        old = {"steps": [step(1, "A", "DRAW", "Island")]}
        new = {"steps": [step(1, "A", "DRAW", "Swamp")]}
        self.assertTrue(tri.divergence_info(old, new)["hidden_cause"])

    def test_grouping_and_fanout_representatives(self):
        old_g = {f"DCT__EE__Stompy__0{i}": {"winner": "A", "round": 5} for i in range(5)}
        new_g = {k: dict(v, winner="B" if k.endswith("0") else "A") for k, v in old_g.items()}
        info = {"actor": "B", "phase": "MAIN_1", "kind_old": "CAST_SPELL", "card_old": "Rancor",
                "kind_new": "CAST_SPELL", "card_new": "Vines"}
        key = tri.group_key("DCT__EE__Stompy__00", info, None)
        self.assertEqual(key, "EE/Stompy|Stompy|MAIN_1|CAST_SPELL:Rancor->CAST_SPELL:Vines")
        groups = {key: sorted(old_g)}
        plan = tri.fanout_plan(groups, old_g, new_g, batch=8)
        listed = re.findall(r"packets/(\S+)\.md", plan)
        self.assertEqual(len(listed), 2)                       # a group of 5: two representatives
        self.assertEqual(listed[0], "DCT__EE__Stompy__00")    # the win -> loss game first
        self.assertIn("group size 5", plan)


class Judge(unittest.TestCase):
    def test_binary_arms(self):
        s = spec()
        new_jobs, old_jobs = tri.judge_jobs(s, ["DCT__EE__Stompy__03"], 1, "binary", None, Path("/n"), Path("/o"),
                                            Path("/n/mtg"), Path("/o/mtg"), Path("/n/c.json"), Path("/o/c.json"))
        arms = {j["name"].rsplit("__", 1)[1] for j in new_jobs}
        self.assertEqual(arms, {"NO", "NN"})
        self.assertEqual({j["name"].rsplit("__", 1)[1] for j in old_jobs}, {"ON", "OO"})
        # both seats of the moved deal + one second-set deal per seat, for each arm
        self.assertEqual(len(new_jobs), 2 * 2 * 2)
        no = [j for j in new_jobs if j["name"] == "DCT__EE__Stompy__03__NO"][0]
        self.assertEqual(no["duel"]["proc"], "split")
        self.assertEqual(no["duel"]["opponent_bin"], "/o/mtg")
        self.assertTrue(no["deck"].startswith("/n/") and no["duel"]["deck"].startswith("/o/"))
        on = [j for j in old_jobs if j["name"] == "DCT__EE__Stompy__03__ON"][0]
        self.assertEqual(on["duel"]["opponent_bin"], "/n/mtg")
        self.assertTrue(on["deck"].startswith("/o/") and on["duel"]["deck"].startswith("/n/"))
        # the paired deal keeps the census seeds
        self.assertEqual(no["seed"], dc.deck_seed(s, "EE", 3))
        for j in new_jobs + old_jobs:
            for k in j:
                self.assertFalse(k.endswith("_flags"), k)

    def test_wire_mismatch_drops_cross_arms(self):
        s = spec()
        new_jobs, old_jobs = tri.judge_jobs(s, ["DCT__EE__Stompy__03"], 0, "binary", None, "/n", "/o", "/n/mtg",
                                            "/o/mtg", "/n/c.json", "/o/c.json", cross=False)
        arms = {j["name"].rsplit("__", 1)[1] for j in new_jobs + old_jobs}
        self.assertEqual(arms, {"NN", "OO"})

    def test_lever_arms_flags_inside_duel(self):
        s = spec()
        lever = {"MTG_X": True}
        jobs, old_jobs = tri.judge_jobs(s, ["DCT__EE__Stompy__03"], 0, "lever", lever, None, None, None, None, None,
                                        None)
        self.assertEqual(old_jobs, [])
        by = {j["name"].rsplit("__", 1)[1]: j for j in jobs if j["name"].startswith("DCT__EE__Stompy__03")}
        self.assertEqual(by["NO"]["flags"], {"MTG_X": True})
        self.assertEqual(by["NO"]["duel"]["b_flags"], {"MTG_X": False})
        self.assertEqual(by["ON"]["flags"], {"MTG_X": False})
        self.assertEqual(by["ON"]["duel"]["b_flags"], {"MTG_X": True})
        self.assertEqual(by["OO"]["duel"]["b_flags"], {"MTG_X": False})
        self.assertNotIn("proc", by["NO"]["duel"])


class ResumePreempt(unittest.TestCase):
    """duel_census.py run --resume end to end, on a FAKE engine (test/duel_census_fake_mtg.py) that preempts itself."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        t = Path(self.tmp.name)
        self.run_dir = t / "run"
        fake = t / "fake_mtg.py"
        fake.write_text((HERE / "duel_census_fake_mtg.py").read_text())
        fake.chmod(0o755)
        sp = json.loads(dc.SPEC.read_text())
        sp["deals"] = 2                                   # 40 games
        self.spec = t / "spec.json"
        self.spec.write_text(json.dumps(sp))
        self.saved = (dc.RESULTS, dc.REPORT_DIR, dc.GT, dc.snapshot_inputs, dict(os.environ))
        dc.RESULTS, dc.REPORT_DIR, dc.GT = t / "results.json", t / "report", t / "gt.json"

        def light_snapshot(spec, run_dir, binary):        # the binary and cards only (the decks are 60 MB)
            snap = Path(run_dir) / "inputs"
            (snap / "src" / "cards" / "data").mkdir(parents=True)
            import shutil
            shutil.copy2(binary, snap / dc.KAB)
            os.link(snap / dc.KAB, snap / "mtg")
            (snap / "src" / "cards" / "data" / "cards.json").write_text("{}")
            return snap
        dc.snapshot_inputs = light_snapshot
        os.environ.update({"MTG_BIN": str(fake), "MTG_PGO": "0"})
        for k in ("FAKE_KILL_AFTER", "FAKE_DOUBLE"):
            os.environ.pop(k, None)

    def tearDown(self):
        dc.RESULTS, dc.REPORT_DIR, dc.GT, dc.snapshot_inputs, env = self.saved
        os.environ.clear()
        os.environ.update(env)
        self.tmp.cleanup()

    def run_tier(self, *extra, kill=0, double=False):
        os.environ.pop("FAKE_KILL_AFTER", None)
        os.environ.pop("FAKE_DOUBLE", None)
        if kill:
            os.environ["FAKE_KILL_AFTER"] = str(kill)
        if double:
            os.environ["FAKE_DOUBLE"] = "1"
        return dc.main(["--spec", str(self.spec), "run", "--run-dir", str(self.run_dir), "--threads", "1", *extra])

    def duel_lines(self, name="batch.err"):
        return [l for l in (self.run_dir / name).read_text().splitlines() if l.startswith("[duel] ")]

    def test_preempt_resume_finish(self):
        self.assertEqual(self.run_tier("--resume", kill=7), dc.PREEMPTED)
        self.assertFalse((self.run_dir / "batch.DONE").exists())          # a preemption finishes nothing
        self.assertTrue((self.run_dir / dc.RESUMABLE).exists())
        self.assertFalse(dc.RESULTS.exists())
        self.assertEqual(len(self.duel_lines()), 7)
        sha = dc.sha256(self.run_dir / "inputs" / dc.KAB)
        # Preempted again after a game printed its line but before it was banked: the resume replays it.
        self.assertEqual(self.run_tier("--resume", kill=5, double=True), dc.PREEMPTED)
        self.assertEqual(len(self.duel_lines()), 12)                      # appended, not truncated
        rc = self.run_tier("--resume")
        self.assertEqual(rc, 3)                                           # verified; no GT yet, so every game "moved"
        self.assertEqual(len(self.duel_lines("batch.err.raw")), 41)       # the replayed game printed twice ...
        self.assertEqual(len(self.duel_lines()), 40)                      # ... and was collapsed to one line
        res = json.loads(dc.RESULTS.read_text())
        self.assertEqual(res["verify"]["errors"], [])
        self.assertEqual(len(res["games"]), 40)
        self.assertEqual(dc.sha256(self.run_dir / "inputs" / dc.KAB), sha)   # never re-snapshot on resume
        self.assertEqual(json.loads((self.run_dir / "meta.json").read_text())["resumes"], 2)
        # A finished run: --resume re-checks it, without --resume (and no --fresh) it refuses.
        self.assertEqual(self.run_tier("--resume"), 3)
        self.assertEqual(self.run_tier(), 2)

    def test_resume_of_a_different_run_starts_afresh(self):
        self.assertEqual(self.run_tier("--resume", kill=3), dc.PREEMPTED)
        sp = json.loads(self.spec.read_text())
        sp["deals"] = 1
        self.spec.write_text(json.dumps(sp))
        self.assertEqual(self.run_tier("--resume"), 3)
        self.assertEqual(len(self.duel_lines()), 20)                      # the old run's lines are gone

    def test_differing_duplicates_are_left_for_the_gate(self):
        self.run_dir.mkdir(parents=True)
        a = "[duel] job=J gi=1 winner=A round=5 a_digest=1 b_digest=2\n"
        (self.run_dir / "batch.err").write_text(a + a.replace("round=5", "round=6") + a.replace("job=J", "job=K"))
        self.assertEqual(dc.dedupe_duel_lines(self.run_dir), 0)
        self.assertEqual(len(self.duel_lines()), 3)


class RouteCheck(unittest.TestCase):
    def test_route_jobs(self):
        s = spec()
        jobs = tri.route_jobs(s, [0], "/n", "/n/mtg", "/n/c.json", foreign=("/f/mtg", "/f/c.json", "/f"), foreign_n=2)
        nn = [j for j in jobs if j["name"].endswith("__NN")]
        fx = [j for j in jobs if j["name"].endswith("__FX")]
        self.assertEqual(len(nn), 20)                         # every ordered tier pairing, deal 0
        self.assertEqual(len(fx), 2)
        self.assertTrue(all(j["duel"]["proc"] == "split" and j["duel"]["opponent_bin"] == "/n/mtg" for j in nn))
        self.assertEqual(fx[0]["duel"]["opponent_bin"], "/f/mtg")
        self.assertTrue(fx[0]["duel"]["deck"].startswith("/f/") and fx[0]["deck"].startswith("/n/"))
        # same seeds as the tier's game
        base = dc.make_job(s, *dc.sides(nn[0]["name"].rsplit("__", 1)[0]))
        self.assertEqual((nn[0]["seed"], nn[0]["duel"]["seed"]), (base["seed"], base["duel"]["seed"]))

    def test_route_compare(self):
        g = {"winner": "A", "round": 5, "a_digest": "1", "b_digest": "2", "a_rdigest": "3", "b_rdigest": "4"}
        tier = {"DCT__EE__Stompy__00": dict(g), "DCT__Stompy__EE__00": dict(g)}
        rows = {"DCT__EE__Stompy__00__NN": dict(g), "DCT__Stompy__EE__00__NN": dict(g, b_rdigest="x"),
                "DCT__EE__Stompy__00__FX": dict(g)}
        r = tri.route_compare(tier, rows, {"DCT__EE__Stompy__00__FX": 0})
        self.assertEqual(r["nn_same"], ["DCT__EE__Stompy__00__NN"])
        self.assertEqual([x[0] for x in r["nn_diff"]], ["DCT__Stompy__EE__00__NN"])
        self.assertEqual(r["fx_ok"], ["DCT__EE__Stompy__00__FX"])
        r = tri.route_compare(tier, rows, {"DCT__EE__Stompy__00__NN": 1, "DCT__EE__Stompy__00__FX": 1})
        self.assertIn("DCT__EE__Stompy__00__NN", [x[0] for x in r["nn_diff"]])   # a gap is never identical
        self.assertEqual(r["fx_gap"], ["DCT__EE__Stompy__00__FX"])


class Baseline(unittest.TestCase):
    def test_baseline_dir_from_gt_meta(self):
        with tempfile.TemporaryDirectory() as tmp:
            gt = Path(tmp) / "gt.json"
            base = Path(tmp) / "base"
            base.mkdir()
            saved = dc.GT
            try:
                dc.GT = gt
                self.assertEqual(dc.baseline_dir(), dc.BASELINE_DIR)          # no GT: the legacy location
                gt.write_text(json.dumps({"meta": {"baseline_dir": str(base)}}))
                self.assertEqual(dc.baseline_dir(), base)
                gt.write_text(json.dumps({"meta": {"baseline_dir": str(base / "gone")}}))
                self.assertEqual(dc.baseline_dir(), dc.BASELINE_DIR)          # recorded but absent: fall back
            finally:
                dc.GT = saved

    def test_shared_root_is_the_primary_checkout(self):
        # BASELINES_ROOT is on the primary checkout's build volume, whichever worktree the tools run from.
        self.assertEqual(dc.BASELINES_ROOT.parts[-3:], ("build", "duel_census", "baselines"))
        self.assertTrue((dc.BASELINES_ROOT.parents[2] / ".git").is_dir())


class Classify(unittest.TestCase):
    def setUp(self):
        self.job = "DCT__EE__Stompy__03"
        self.old = {self.job: {"winner": "A", "round": 5, "a_digest": "1", "b_digest": "2"}}
        self.new = {self.job: {"winner": "B", "round": 6, "a_digest": "1", "b_digest": "9"}}

    def arms(self, no, oo, nn_same=True, oo_same=True):
        row = lambda w, ad="1", bd="9": {"winner": w, "a_digest": ad, "b_digest": bd}
        # NN reproduces the new census game (digests 1/9), OO the ground truth's (1/2): the route identities.
        return {f"{self.job}__NO": row(no), f"{self.job}__OO": row(oo, bd="2" if oo_same else "yy"),
                f"{self.job}__NN": row("B") if nn_same else row("B", bd="zz")}

    def cls(self, arms, iso=None, gaps=(), cross=True):
        rows = tri.classify_game(self.job, self.old, self.new, arms, iso or {}, set(gaps), cross=cross)
        return {r["deck"]: r["class"] for r in rows}

    def test_own_play(self):
        self.assertEqual(self.cls(self.arms(no="B", oo="A"))["EE"], "OWN-PLAY")

    def test_opponent_side(self):
        self.assertEqual(self.cls(self.arms(no="A", oo="A"))["EE"], "OPPONENT-SIDE")

    def test_phantom_and_route_gap(self):
        iso = {self.job + "__ISO": {"a_digest": "1", "b_digest": "different"}}
        self.assertEqual(self.cls(self.arms(no="B", oo="A"), iso=iso)["EE"], "PHANTOM")
        self.assertEqual(self.cls(self.arms(no="B", oo="A", nn_same=False))["EE"], "ROUTE-GAP")
        # the old build's twin: OO over the split must reproduce the ground truth's in-process game
        self.assertEqual(self.cls(self.arms(no="B", oo="A", oo_same=False))["EE"], "ROUTE-GAP")

    def test_wire_mismatch_is_route_gap(self):
        self.assertEqual(self.cls(self.arms(no="B", oo="A"), cross=False)["EE"], "ROUTE-GAP")

    def test_winner_side_no_regression(self):
        self.assertEqual(self.cls(self.arms(no="B", oo="A"))["Stompy"], "RESULT-BETTER")


if __name__ == "__main__":
    unittest.main(verbosity=1)
