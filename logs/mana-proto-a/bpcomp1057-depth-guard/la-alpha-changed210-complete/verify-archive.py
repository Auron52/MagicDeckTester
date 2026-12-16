#!/usr/bin/env python3
"""Verify the matched 210-game lookahead-alpha screen and archived baseline."""

import gzip
import hashlib
import json
import re
import tarfile
from pathlib import Path

here = Path(__file__).resolve().parent
baseline = here.parent / "once-price-changed210" / "combined-off.out"
meta = json.loads((here / "meta.json").read_text())
assert meta["source_commit"] == "5c27fd44b3011ada1ccc21ea78619890fb650087"
assert meta["source_tree"] == "611e3d8f859c8ad13cded74672fc009a8b79adf3"
assert meta["binary_sha256"] == "80851d4d3b6e3da382ecc88ff18d85994ddfa13b765004ac60640eba8cbc58b6"
assert meta["archived_combined_baseline_sha256"] == hashlib.sha256(baseline.read_bytes()).hexdigest()
assert meta["workers"] == 32

jobs = json.loads((here / "manifest.json").read_text())["jobs"]
names = {job["name"] for job in jobs}
assert len(jobs) == len(names) == 210 and all(job["games"] == 1 for job in jobs)
pattern = re.compile(r"^([^:]+): played=(\d+) avg=([\d.]+) digest=([0-9a-f]+)"
                     r" ms=(\d+) units=(\d+) cpu=(\d+)")

def batch_rows(path):
    rows = {}
    for line in path.read_text().splitlines():
        if match := pattern.match(line):
            rows[match[1]] = (int(match[2]), float(match[3]), match[4], int(match[6]))
    assert set(rows) == names
    return rows

assert set(meta["controls"]) == {"110", "126"}
for alpha in ("110", "126"):
    control = meta["controls"][alpha]
    assert control["exit"] == 0 and control["fd_count"] == 0
    assert control["flags"]["MTG_LA_START_ALPHA_PCT"] == alpha
    assert all(control["flags"][key] == "1" for key in
               ("MTG_BP_DEV_SEQ_ALL", "MTG_DVS_DEFER_DEPTH_GUARD",
                "MTG_AUGMENT_HASTE_SPLIT", "MTG_EDF_EMPTY_M2_MIRROR"))
    assert set(control["rows"]) == names
    out = (here / alpha / "batch.out").read_text()
    assert "=== BATCH done (210 jobs, 210 games) ===" in out
    assert "[fd-diverge]" not in gzip.open(here / alpha / "batch.err.gz", "rt").read()
    batch = batch_rows(here / alpha / "batch.out")
    with tarfile.open(here / alpha / "wins.tar.gz") as tar:
        assert len(tar.getmembers()) == 420
        for job in jobs:
            name = job["name"]
            win = tar.extractfile(f"wins/{name}.wins").read().decode().split()
            units = tar.extractfile(f"wins/{name}.units").read().decode().split()
            assert int(win[0]) == int(units[0]) == job["game_index"]
            row = [int(win[1]), win[2], int(units[1])]
            assert row == control["rows"][name]
            assert batch[name][0] == 1 and batch[name][3] == row[2]

assert batch_rows(here / "110" / "batch.out") == batch_rows(baseline)
off = meta["controls"]["110"]["rows"]
on = meta["controls"]["126"]["rows"]
win_changes = {name: (off[name], on[name]) for name in names if off[name][:2] != on[name][:2]}
assert win_changes == {
    "a_default__Dragonstorm_1534904":
        ([-1, "9c02c8132daa2c40", 36908], [7, "65e7f85dfebdb38d", 50556])
}
unit_changes = {name for name in names if off[name][2] != on[name][2]}
assert unit_changes == {"a_default__Bruna_1525724", "a_default__Dragonstorm_1534904"}
assert off["a_default__Bruna_1525724"] == [6, "2557458e9b8c6a28", 43516]
assert on["a_default__Bruna_1525724"] == [6, "2557458e9b8c6a28", 51869]
print("verified: 210 exact baseline rows; only Dragonstorm 1534904 wins earlier, Bruna units rise")
