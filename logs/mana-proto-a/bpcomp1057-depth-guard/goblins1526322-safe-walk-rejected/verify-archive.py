#!/usr/bin/env python3
"""Verify the pinned, final-source Goblins conditional-walk probe."""

import gzip
import json
import re
from pathlib import Path


ROOT = Path(__file__).resolve().parent
META = json.loads((ROOT / "meta.json").read_text())
MANIFEST = json.loads((ROOT / "manifest.json").read_text())
assert META["source_commit"] == "89758c128b4fc5b09c3885117d06c25766f49df4"
assert META["release_binary_sha256"] == "dfafe6d3f03fc14132a759096b307c4d35f614572b570df5b80714d087557e0a"
assert [j["name"] for j in MANIFEST["jobs"]] == ["old__Goblins_1526322", "trial__Goblins_1526322"]
assert [j["seed"] for j in MANIFEST["jobs"]] == [1526322, 1526322]

for mode in ("base", "safe", "verify"):
    out = (ROOT / f"{mode}.out").read_text()
    err = gzip.open(ROOT / f"{mode}.err.gz", "rt").read()
    assert "=== BATCH done (2 jobs, 2 games) ===" in out, mode
    for arm, turn, digest, units in (
        ("old", "3.0000", "3c2030e99fbfde37", "103185"),
        ("trial", "4.0000", "b95f67a257af89bc", "109782"),
    ):
        line = next(l for l in out.splitlines() if l.startswith(f"{arm}__Goblins_1526322:"))
        assert f"avg={turn}" in line and f"digest={digest}" in line and f"units={units}" in line, (mode, line)
        assert f"[win] job={arm}__Goblins_1526322 gi=1526322 wt={turn[0]}" in err, mode
    assert "fd-diverge" not in err and "[augment-safe-walk] VIOLATION" not in err, mode
    t2 = next(l for l in err.splitlines() if l.startswith("[p16]") and " T2 " in l and "used=54002" in l)
    assert "limit=54000" in t2 and "P2:53534" in t2, mode
    p17 = next(l for l in err.splitlines() if l.startswith("[p17]") and "trial__Goblins_1526322" in l and " T2 " in l)
    final_p2 = re.findall(r" P2:([^ ]+)", p17)[-1].split(",")
    assert final_p2[34] == "51118", (mode, final_p2[34])
    if mode == "base":
        assert "[augment-safe-scope]" not in err, mode
    else:
        assert err.count("[aug-safe-trace]") == 71, mode
        assert err.count("[augment-safe-scope]") == 71, mode
        assert err.count("[augment-safe-dfs]") == 71, mode
        bounds = [tuple(map(int, m.groups())) for m in re.finditer(
            r"\[aug-safe-trace\] t2 base=(\d+) safe_bound=(\d+) safe_cost_sum=(\d+) n=(\d+)", err)]
        assert len(bounds) == 71 and {b[1] for b in bounds} == {0, 1, 2}, mode
        assert min(b[2] for b in bounds) == 8 and max(b[2] for b in bounds) == 15, mode
    if mode == "safe":
        assert "[augment-safe-refuse]" not in err, mode
    if mode == "verify":
        # The print-only trace emits at most eight lines per enumeration scope.
        assert err.count("[augment-safe-refuse]") == 304, mode
print("OK: pinned three-mode Goblins safe-walk probe, 71 scopes, 304 traced refusals, zero violations")
