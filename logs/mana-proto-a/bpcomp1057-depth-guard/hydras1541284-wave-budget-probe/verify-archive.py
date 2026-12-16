#!/usr/bin/env python3
"""Check the Hydras 1541284 same-binary budget and decision-census controls."""
import csv
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent
EXPECTED = {
    "old20": (20, "6.0000", "9b50e3cf1d1c2bdc", 69279, 1, 11543),
    "trial20": (20, "7.0000", "5fd39a5667e61cd5", 77389, 1, 11334),
    "old40": (40, "6.0000", "9b50e3cf1d1c2bdc", 66535, 0, 12778),
    "trial40": (40, "6.0000", "9b50e3cf1d1c2bdc", 91385, 0, 13011),
    "old80": (80, "6.0000", "9b50e3cf1d1c2bdc", 73418, 0, 13592),
    "trial80": (80, "6.0000", "9b50e3cf1d1c2bdc", 83673, 0, 13592),
}

for name, (budget, avg, digest, units, stopped, scored) in EXPECTED.items():
    manifest = ROOT / (f"{name}.json" if budget != 20 else f"{name}-manifest.json")
    job = json.loads(manifest.read_text())["jobs"][0]
    assert job["seed"] == job["game_index"] == 1541284
    assert job["games"] == 1 and job["max_turns"] == 8
    if budget != 20:
        assert job["depth"] == 5 and job["budget_ms"] == budget
    else:
        assert "depth" not in job and "budget_ms" not in job
    err = (ROOT / f"{name}.err").read_text()
    out = (ROOT / f"{name}.out").read_text()
    assert f"depth=5 budget={budget}ms" in err
    assert f"avg={avg} digest={digest}" in out
    assert f"units={units}" in out
    wave = next(line for line in err.splitlines() if line.startswith("[bp-waves]"))
    assert int(re.search(r"budget-stopped=(\d+)", wave).group(1)) == stopped
    assert int(re.search(r"scored=(\d+)", wave).group(1)) == scored

rows = {}
for arm, expected_units in (("old", 69279), ("trial", 77389)):
    out = (ROOT / f"{arm}-census.out").read_text()
    assert f"units={expected_units}" in out
    with (ROOT / f"{arm}-census.csv").open() as handle:
        rr = list(csv.DictReader((line for line in handle if not line.startswith("#")), delimiter="\t"))
    assert all(r["contended"] == "0" for r in rr)
    # Ten units are charged outside the decision roots in both arms.
    assert sum(int(r["units"]) for r in rr) == expected_units - 10
    rows[arm] = {int(r["turn"]): r for r in rr}
assert all(rows["old"][turn]["units"] == rows["trial"][turn]["units"] for turn in range(1, 6))
assert int(rows["old"][6]["units"]) == 10167
assert int(rows["trial"][6]["units"]) == 18276
assert int(rows["trial"][6]["u_enum_charge"]) - int(rows["old"][6]["u_enum_charge"]) == 8324
assert int(rows["old"][6]["u_fs_bp_wave"]) - int(rows["trial"][6]["u_fs_bp_wave"]) == 209
walk = (ROOT / "trial-walkcheck.err").read_text()
assert "walk_check=28436/14931/0/0/0" in walk
assert "units=77389" in (ROOT / "trial-walkcheck.out").read_text()
assert "avg=7.0000 digest=5fd39a5667e61cd5" in (ROOT / "trial-walkcheck.out").read_text()
print("Hydras 1541284 budget/census archive: OK")
