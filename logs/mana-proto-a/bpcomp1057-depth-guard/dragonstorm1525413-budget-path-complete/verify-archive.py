#!/usr/bin/env python3
"""Check the exact game receipts and the corrected turn-one budget finding."""
import gzip
import json
from pathlib import Path

root = Path(__file__).resolve().parent
expected = {
    "old": (4, "e6dd84a21e861709", 15026),
    "trial": (5, "0d8c92ca96709aba", 58705),
}
for d in ("fsw-path-t1", "fsw-path-t2", "p17"):
    p = root / d
    manifest = json.loads((p / "manifest.json").read_text())
    assert len(manifest["jobs"]) == 2
    assert "BATCH done (2 jobs, 2 games)" in (p / "batch.out").read_text()
    err = gzip.open(p / "batch.err.gz", "rt").read()
    assert "[fd]" not in err, d
    for job in manifest["jobs"]:
        arm = job["name"].split("__", 1)[0]
        wt, digest, units = expected[arm]
        assert job["seed"] == job["game_index"] == 1525413
        assert (p / "wins" / (job["name"] + ".wins")).read_text().strip() == f"1525413 {wt} {digest}"
        assert (p / "wins" / (job["name"] + ".units")).read_text().strip() == f"1525413 {units}"
    if d == "fsw-path-t1":
        assert "P4:14293/0/0/1/4" in err
        assert "P4:17279/0/0/1/9" in err
        assert "T1 d4 oppL=19 tc=-1 p=land=Dwarven Hold;Lotus Bloom,Lotus Bloom, fresh=0 after=19 tail=4" in err
    if d == "fsw-path-t2":
        assert "T1:Dwarven Hold;Lotus Bloom,Lotus Bloom,| T2 d3 oppL=19 tc=-1 p=land=Mercadian Bazaar; fresh=0 after=19 tail=4" in err
    if d == "p17":
        assert "P4:" in err
print("Dragonstorm budget-path archive verified: six exact game receipts and trace witnesses")
