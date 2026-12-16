#!/usr/bin/env python3
"""Verify the combined alpha/Bloom four-seed Release replay."""

import gzip
import json
import tarfile
from pathlib import Path

here = Path(__file__).resolve().parent
meta = json.loads((here / "meta.json").read_text())
assert meta["source_tree"] == "db5b06c86ba40786de0cadf1bd2b15f2a6492774"
assert meta["release_binary_sha256"] == "48d87cad963b2a7a9aca5399594f205ff8cc79e0e12c019e7e46e6978de56f44"
assert meta["exit"] == 0
assert meta["flags"]["MTG_LA_START_ALPHA_PCT"] == "126"
assert meta["flags"]["MTG_DRAGONSTORM_T1_BLOOM_FRONT"] == "1"
jobs = json.loads((here / "manifest.json").read_text())["jobs"]
assert len(jobs) == 8
assert "=== BATCH done (8 jobs, 8 games) ===" in (here / "batch.out").read_text()
assert "[fd-diverge]" not in gzip.open(here / "batch.err.gz", "rt").read()
expected = {
    "o": {1525305: (4, "1db78f009f54950c", 29954),
          1525413: (4, "e6dd84a21e861709", 916),
          1534607: (5, "bb259f0b97515d5a", 20454),
          1534904: (7, "65e7f85dfebdb38d", 46753)},
    "a": {1525305: (5, "617abd1977ed82ef", 36212),
          1525413: (4, "e6dd84a21e861709", 976),
          1534607: (4, "0ece83f46b34a5b2", 549),
          1534904: (7, "65e7f85dfebdb38d", 50556)},
}
with tarfile.open(here / "wins.tar.gz") as tar:
    assert len(tar.getmembers()) == 16
    for job in jobs:
        arm, seed, name = job["name"][0], job["seed"], job["name"]
        assert job["game_index"] == seed and job["games"] == 1
        assert bool(job["flags"].get("MTG_MANA_SOLVER_AUGMENT", False)) == (arm == "a")
        win = tar.extractfile(f"wins/{name}.wins").read().decode().split()
        units = tar.extractfile(f"wins/{name}.units").read().decode().split()
        assert int(win[0]) == int(units[0]) == seed
        assert (int(win[1]), win[2], int(units[1])) == expected[arm][seed]
print("verified: combined alpha/Bloom four-seed rows; A net neutral on changed seeds")
