#!/usr/bin/env python3
"""Verify the flag-off, once-price and tiny-cache Goblins replays."""

import gzip
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent
EXPECTED = {
    "off": (("3.0000", "3c2030e99fbfde37", 103185),
            ("4.0000", "b95f67a257af89bc", 109782)),
    "once": (("3.0000", "3c2030e99fbfde37", 21444),
             ("3.0000", "3c2030e99fbfde37", 21552)),
    "tiny": (("3.0000", "3c2030e99fbfde37", 21444),
             ("3.0000", "3c2030e99fbfde37", 21552)),
}
COUNTS = {"once": (770, 638, 638, 5120), "tiny": (770, 15132, 15132, 228831)}

for mode, expected in EXPECTED.items():
    out = (ROOT / f"{mode}.out").read_text()
    err = gzip.open(ROOT / f"{mode}.err.gz", "rt").read()
    assert "=== BATCH done (2 jobs, 2 games) ===" in out, mode
    assert "fd-diverge" not in err, mode
    for arm, (turn, digest, units) in zip(("old", "trial"), expected):
        row = next(line for line in out.splitlines() if line.startswith(f"{arm}__Goblins_1526322:"))
        assert f"avg={turn}" in row and f"digest={digest}" in row and f"units={units}" in row, (mode, row)
    match = re.search(r"\[bp-repeat-price-once\] marks=(\d+) repeats=(\d+)"
                      r" enum_calls=(\d+) raw_visits=(\d+)", err)
    if mode == "off":
        assert match is None
        assert "used=54002 limit=54000" in err
    else:
        assert match is not None and tuple(map(int, match.groups())) == COUNTS[mode], mode
        assert "[plan-ledger] on=1" in err

tiny_err = gzip.open(ROOT / "tiny.err.gz", "rt").read()
assert "muted_recomputes=36646" in tiny_err
print("OK: Goblins original and A rows, once-price recovery, tiny-cache parity, zero forecast divergence")
