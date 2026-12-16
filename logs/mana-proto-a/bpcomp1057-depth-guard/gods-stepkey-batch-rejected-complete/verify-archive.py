#!/usr/bin/env python3
"""Verify the archived Gods key-batching comparison against published rows."""

import hashlib
import json
import re
from pathlib import Path

here = Path(__file__).resolve().parent
published = here.parent / "full-candidate-combined-1536000-complete/batch.out"
row = re.compile(r"^(\S+): played=(\d+) avg=([\d.]+) digest=([0-9a-f]+) ms=(\d+) units=(\d+) cpu=(\d+)")


def rows(path):
    result = {}
    for line in path.read_text().splitlines():
        match = row.match(line)
        if match:
            result[match[1]] = (int(match[2]), float(match[3]), match[4], int(match[6]), int(match[7]))
    return result


expected = rows(published)
manifest = here / "manifest-trial.json"
assert len(json.loads(manifest.read_text())["jobs"]) == 20
assert hashlib.sha256(manifest.read_bytes()).hexdigest() == json.loads((here / "cpu.json").read_text())["manifest_sha256"]
meta = json.loads((here / "cpu.json").read_text())
assert meta["source_trees"] == {
    "base": "8b8debb67739aa68da565f1373a0bb8537c32a28",
    "test": "69a34b75a979688b7a9c3a26a75076392d0cf0e8",
}
assert [p["label"] for p in meta["passes"]] == ["base1", "test1", "test2", "base2"]
for name in ("identity", "base1", "test1", "test2", "base2", "perf_base", "perf_test"):
    actual = rows(here / f"{name}.out")
    assert len(actual) == 20 and sum(v[0] for v in actual.values()) == 200, name
    assert all(v[:4] == expected[k][:4] for k, v in actual.items()), name
    assert sum(v[3] for v in actual.values()) == 9333298, name
    assert (here / f"{name}.err").read_text().count("[fd-diverge]") == 3, name
for entry in meta["passes"]:
    name = entry["label"]
    assert entry["exit"] == 0 and entry["mismatches"] == {}, name
    assert sum(v[4] for v in rows(here / f"{name}.out").values()) == entry["cpu_ms"], name
    assert entry["units"] == 9333298 and entry["fd_count"] == 3, name

base_cpu = [p["cpu_ms"] for p in meta["passes"] if p["label"].startswith("base")]
test_cpu = [p["cpu_ms"] for p in meta["passes"] if p["label"].startswith("test")]
assert abs(meta["mean_test_base_ratio"] - sum(test_cpu) / sum(base_cpu)) < 1e-12
for name, instructions, cycles in (
    ("perf_base", 6091943590642, 3702554523116),
    ("perf_test", 6029294415919, 3659226453433),
):
    stat = (here / f"{name}.stat").read_text()
    assert str(instructions) in stat and str(cycles) in stat, name
print("verified: seven exact 200-game outputs, four CPU passes, paired perf counters")
