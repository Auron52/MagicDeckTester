#!/usr/bin/env python3
from pathlib import Path
import gzip
import json
import re

root = Path(__file__).resolve().parent
meta = json.loads((root / "meta.json").read_text())
assert meta["source_commit"] == "aa9ccf39e"
assert meta["release_sha256"] == "ae7332a9c144970515f609d5f5f0d473b16a14b4594f9fefee4c2deb00dfc5bd"
assert len(json.loads((root / "manifest.json").read_text())["jobs"]) == 1
rows = []
for arm in ("off", "on"):
    out = (root / f"{arm}.out").read_text()
    with gzip.open(root / f"{arm}.err.gz", "rt") as stream:
        err = stream.read()
    assert "[play] trial__Hydras" in err
    assert "WARNING: MTG_AUGMENT_WALK_STAGE" not in err
    m = re.search(r"trial__Hydras[^\n]* played=1 avg=([0-9.]+) digest=([0-9a-f]+) ms=[0-9]+ units=([0-9]+)", out)
    assert m, out
    rows.append((float(m.group(1)), m.group(2), int(m.group(3))))
assert rows == [(7.0, "5fd39a5667e61cd5", 77389)] * 2, rows
print("OK: flag-off and flag-on exact Hydras T7/digest/units; no local repair")
