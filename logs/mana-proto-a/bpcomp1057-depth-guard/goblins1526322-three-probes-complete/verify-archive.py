#!/usr/bin/env python3
"""Verify the four matched Goblins probe arms and the unsafe-walk cause."""
import gzip
import json
import re
from pathlib import Path

root = Path(__file__).resolve().parent
meta = json.loads((root / "meta.json").read_text())
assert meta["source_commit"] == "5f06e1c68cb0dc0ecf06de6358ea019a53f8a14b"
assert meta["source_tree"] == "ceec4bb2ffe8d67974402fd712bf3807f89ce29d"
assert meta["binary_sha256"] == "bf80a7ee02c0e4e3f106569075066effb24a2f5d605c018473c4d6740fa98c43"
assert meta["build"] == "Release" and meta["seed"] == 1526322
jobs = json.loads((root / "manifest.json").read_text())["jobs"]
assert {j["name"] for j in jobs} == {"old__Goblins_1526322", "trial__Goblins_1526322"}
for job in jobs:
    assert job["seed"] == job["game_index"] == 1526322 and job["games"] == 1
    assert job["deck"] == "decks/Goblins/Goblins.cod"
    assert job["profile"] == "decks/Goblins/Goblins.profile.json"
    assert job["max_turns"] == 8 and job["starting_life"] == 20 and job["opponent_heads"] == 1
    assert job["flags"].get("MTG_MANA_SOLVER_AUGMENT", False) == job["name"].startswith("trial__")

published = json.load(gzip.open(root.parent / "full-b24-1526000-complete" / "all-games.json.gz", "rt"))["Goblins"]
expected = {"old": published["old"]["1526322"], "trial": published["trial"]["1526322"]}
assert (expected["old"]["wt"], expected["trial"]["wt"]) == (3, 4)
assert (expected["old"]["units"], expected["trial"]["units"]) == (103185, 109782)

logs = {}
for mode in ("base", "group", "pashalik", "skirk"):
    folder = root / mode
    out = (folder / "batch.out").read_text()
    err = gzip.open(folder / "batch.err.gz", "rt").read()
    logs[mode] = err
    assert "=== BATCH done (2 jobs, 2 games) ===" in out
    assert "[fd-diverge]" not in err and "[fd]" not in err
    for arm in ("old", "trial"):
        name = f"{arm}__Goblins_1526322"
        wt = expected[arm]["wt"]
        digest = expected[arm]["digest"]
        units = expected[arm]["units"]
        if mode == "pashalik":
            if arm == "old":
                units = 66196
            else:
                digest, units = "ae8996e9c41f5bc4", 109852
        assert (folder / "wins" / f"{name}.wins").read_text().strip() == f"1526322 {wt} {digest}"
        assert (folder / "wins" / f"{name}.units").read_text().strip() == f"1526322 {units}"
        assert f"{name}: played=1 avg={wt:.4f}" in out

assert logs["base"].count(" T2 sm=1 ") >= 2
assert "used=47400 limit=54000" in logs["base"]
assert "used=54002 limit=54000" in logs["base"]
assert "used=10399 limit=54000" in logs["pashalik"]
assert "used=54000 limit=54000" in logs["pashalik"]

lines = logs["group"].splitlines()
cuts = [i for i, line in enumerate(lines) if line.startswith("[win] job=")]
assert len(cuts) == 2
assert lines[cuts[0]].startswith("[win] job=old__")
assert lines[cuts[1]].startswith("[win] job=trial__")
for lo, hi, expect_inf in ((0, cuts[0], 0), (cuts[0] + 1, cuts[1], 71)):
    scope = lines[lo:hi]
    shapes = [line for line in scope if line.startswith("[dbgmulti-bound]")]
    assert len(shapes) == 380
    for line in shapes:
        groups = re.findall(r"\{[^}]*\}", line.split(" groups=", 1)[1].split(" ind=", 1)[0])
        assert all(group.count("|") <= 1 for group in groups)
    assert sum("bound=2147483647" in line for line in shapes) == expect_inf
    assert sum(line.startswith("[aug-walk-inf]") for line in scope) == expect_inf

unsafe = [line for line in lines if line.startswith("[aug-walk-inf]")]
assert len(unsafe) == 71 and all("why=candidate-unsafe" in line and "card=Skirk Prospector" in line for line in unsafe)
cand = [line for line in lines if line.startswith("[aug-cand-unsafe]")]
assert len(cand) == 3 and all("first-soft=in-line sacrifice outlet not built" in line for line in cand)
print("Verified four matched two-arm controls, unchanged group/Skirk outcomes, Pashalik result, and 71 unsafe Skirk bounds")
