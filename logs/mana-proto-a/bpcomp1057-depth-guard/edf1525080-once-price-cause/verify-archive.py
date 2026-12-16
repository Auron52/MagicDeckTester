#!/usr/bin/env python3
"""Verify EDF's changed outcome and repeated-list census."""

import gzip
from pathlib import Path

ROOT = Path(__file__).resolve().parent
EXPECTED = {
    "off": ("7.0000", "10dd02d7b8389871", 82950,
            "eligible=136 first=53 repeats=83 same=83 diff=0 skipped_large=0 skipped_cap=0"
            " repeat_odo=35517 same_odo=35517 diff_odo=0"),
    "once": ("8.0000", "f6a262fcbc5f19d4", 117099,
             "eligible=155 first=153 repeats=2 same=2 diff=0 skipped_large=0 skipped_cap=0"
             " repeat_odo=2492 same_odo=2492 diff_odo=0"),
}
for mode, (turn, digest, units, census) in EXPECTED.items():
    out = (ROOT / f"{mode}.out").read_text()
    err = gzip.open(ROOT / f"{mode}.err.gz", "rt").read()
    assert "=== BATCH done (1 jobs, 1 games) ===" in out, mode
    row = next(line for line in out.splitlines()
               if line.startswith("a_default__EldraziDisplacerFlicker_1525080:"))
    assert f"avg={turn}" in row and f"digest={digest}" in row and f"units={units}" in row, (mode, row)
    assert "fd-diverge" not in err, mode
    assert "[bp-charged-repeat] " + census in err, mode
    if mode == "once":
        assert "[bp-repeat-price-once] marks=153 repeats=138 enum_calls=285 raw_visits=34347" in err
print("OK: EDF T7-to-T8 tradeoff with exact repeated lists in both arms")
