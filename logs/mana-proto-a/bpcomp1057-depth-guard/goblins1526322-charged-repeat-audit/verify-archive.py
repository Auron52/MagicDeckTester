#!/usr/bin/env python3
"""Check the exact charged-repeat census against the pinned Goblins witness."""

import gzip
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent
EXPECTED = {
    "old": ("3.0000", "3c2030e99fbfde37", 103185, 8388, 439, 7949, 78588),
    "trial": ("4.0000", "b95f67a257af89bc", 109782, 7521, 231, 7290, 141688),
}

for arm, (turn, digest, units, eligible, first, repeats, odo) in EXPECTED.items():
    out = (ROOT / f"{arm}.out").read_text()
    err = gzip.open(ROOT / f"{arm}.err.gz", "rt").read()
    assert "=== BATCH done (1 jobs, 1 games) ===" in out, arm
    row = next(line for line in out.splitlines() if line.startswith(f"{arm}__Goblins_1526322:"))
    assert f"avg={turn}" in row and f"digest={digest}" in row and f"units={units}" in row, row
    assert "fd-diverge" not in err, arm
    match = re.search(
        r"\[bp-charged-repeat\] eligible=(\d+) first=(\d+) repeats=(\d+)"
        r" same=(\d+) diff=(\d+) skipped_large=(\d+) skipped_cap=(\d+)"
        r" repeat_odo=(\d+) same_odo=(\d+) diff_odo=(\d+)", err)
    assert match, arm
    got = tuple(map(int, match.groups()))
    assert got == (eligible, first, repeats, repeats, 0, 0, 0, odo, odo, 0), (arm, got)
    assert f"[bp-reenum-why] REPEAT why=0x230 n={repeats} odo={odo}" in err, arm
    assert eligible == first + repeats, arm

assert "used=54002 limit=54000" in gzip.open(ROOT / "trial.err.gz", "rt").read()
print("OK: exact charged repeats, full coverage, zero content differences, unchanged Goblins witness")
