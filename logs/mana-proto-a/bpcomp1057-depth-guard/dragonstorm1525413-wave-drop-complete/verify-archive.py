#!/usr/bin/env python3
"""Verify exact Dragonstorm receipts and print-only wave-drop counts."""
import gzip
import json
from pathlib import Path

root = Path(__file__).resolve().parent
expected = {
    "old": (4, "e6dd84a21e861709", 15026, {"dup-state no-drop": 4141,
                                            "dup-state drop": 979,
                                            "fresh no-drop": 3475,
                                            "fresh drop": 736}),
    "trial": (5, "0d8c92ca96709aba", 58705, {"dup-state no-drop": 12628,
                                               "dup-state drop": 3036,
                                               "fresh no-drop": 3869,
                                               "fresh drop": 1070}),
}
for arm, (wt, digest, units, counts) in expected.items():
    p = root / arm
    jobs = json.loads((p / "manifest.json").read_text())["jobs"]
    assert len(jobs) == 1
    job = jobs[0]
    assert job["seed"] == job["game_index"] == 1525413
    assert "BATCH done (1 jobs, 1 games)" in (p / "batch.out").read_text()
    err = gzip.open(p / "batch.err.gz", "rt").read()
    assert "[fd]" not in err
    assert (p / "wins" / (job["name"] + ".wins")).read_text().strip() == f"1525413 {wt} {digest}"
    assert (p / "wins" / (job["name"] + ".units")).read_text().strip() == f"1525413 {units}"
    for kind, n in counts.items():
        assert f"{n}  T4 d1 {kind}" in err, (arm, kind)
print("Dragonstorm wave-drop archive verified: exact game receipts and eight cross-tab counts")
