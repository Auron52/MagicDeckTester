#!/usr/bin/env python3
"""Verify six exact Dragonstorm lookahead start-gate controls."""

import json
from pathlib import Path

here = Path(__file__).resolve().parent
meta = json.loads((here / "meta.json").read_text())
assert meta["source_commit"] == "5c27fd44b3011ada1ccc21ea78619890fb650087"
assert meta["source_tree"] == "611e3d8f859c8ad13cded74672fc009a8b79adf3"
assert meta["binary_sha256"] == "456ff4d1470f493d67e7e06439408c1b817b56cb594a1e5fdc570976a101e5f6"

original = {
    "1525305": [4, "1db78f009f54950c", 29954],
    "1525413": [4, "e6dd84a21e861709", 15026],
    "1534607": [5, "bb259f0b97515d5a", 20454],
    "1534904": [7, "65e7f85dfebdb38d", 46753],
}
trial = {
    "1525305": [5, "617abd1977ed82ef", 36212],
    "1525413": [5, "0d8c92ca96709aba", 58705],
    "1534607": [4, "0ece83f46b34a5b2", 549],
    "1534904": [-1, "9c02c8132daa2c40", 36908],
}

assert set(meta["controls"]) == {f"{arm}{alpha}" for arm in "ao" for alpha in (110, 126, 130)}
for label, control in meta["controls"].items():
    arm, alpha = label[0], int(label[1:])
    assert control["exit"] == 0 and control["fd_count"] == 0
    assert control["flags"]["MTG_LA_START_ALPHA_PCT"] == str(alpha)
    assert all(control["flags"][key] == "1" for key in
               ("MTG_BP_DEV_SEQ_ALL", "MTG_DVS_DEFER_DEPTH_GUARD",
                "MTG_AUGMENT_HASTE_SPLIT", "MTG_EDF_EMPTY_M2_MIRROR"))
    jobs = json.loads((here / f"{label}.json").read_text())["jobs"]
    assert len(jobs) == 4 and {str(j["seed"]) for j in jobs} == set(original)
    assert all(j["game_index"] == j["seed"] and j["games"] == 1 for j in jobs)
    assert all(j["flags"].get("MTG_MANA_SOLVER_AUGMENT", False) == (arm == "a") for j in jobs)
    assert "=== BATCH done (4 jobs, 4 games) ===" in (here / label / "batch.out").read_text()
    assert "[fd-diverge]" not in (here / label / "batch.err").read_text()
    expected = {k: v[:] for k, v in (trial if arm == "a" else original).items()}
    if arm == "a" and alpha > 110:
        expected["1534904"] = [7, "65e7f85dfebdb38d", 50556]
    assert control["rows"] == expected, label
    for j in jobs:
        seed, name = str(j["seed"]), j["name"]
        win = (here / label / "wins" / f"{name}.wins").read_text().split()
        units = (here / label / "wins" / f"{name}.units").read_text().split()
        assert int(win[0]) == int(units[0]) == j["game_index"]
        assert [int(win[1]), win[2], int(units[1])] == expected[seed]
print("verified: 24 exact game rows; 1.26 and 1.30 recover A 1534904 only")
