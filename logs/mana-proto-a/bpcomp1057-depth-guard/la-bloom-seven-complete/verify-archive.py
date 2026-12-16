#!/usr/bin/env python3
"""Verify the matched alpha/Bloom Dragonstorm screen from archived rows."""

import gzip
import json
import re
import tarfile
from pathlib import Path

here = Path(__file__).resolve().parent
prior = here.parent / "dragonstorm-bloom-pgo-seven-complete" / "all-games.json.gz"
meta = json.loads((here / "meta.json").read_text())
jobs = json.loads((here / "manifest.json").read_text())["jobs"]
analysis = json.loads((here / "analysis.json").read_text())
assert meta["source_tree"] == "db5b06c86ba40786de0cadf1bd2b15f2a6492774"
assert meta["pgo_binary_sha256"] == "83a3cfa12ac0b1be0d77e1e06829033dd8d0be4a0a9e4e253de229f8f1343e39"
assert len(jobs) == 14 and all(j["games"] == 1000 for j in jobs)
assert {j["seed"] for j in jobs} == {1524000, 1525000, 1526000, 1532000, 1533000, 1534000, 1535000}


def score(turn):
    return 9 if turn < 0 else turn


def matched(rows, seeds):
    old = {}
    trial = {}
    for name, games in rows.items():
        target = old if name.startswith("old_bloom__") else trial
        target.update({int(seed): row for seed, row in games.items()})
    assert old.keys() == trial.keys()
    assert seeds <= old.keys()
    changes = {seed: score(trial[seed]["wt"]) - score(old[seed]["wt"]) for seed in seeds}
    return (sum(v < 0 for v in changes.values()),
            sum(v > 0 for v in changes.values()),
            sum(changes.values()),
            {seed: v for seed, v in changes.items() if v})


rows_by_alpha = {}
costs = {}
for alpha in ("110", "126"):
    control = meta["controls"][alpha]
    assert control["exit"] == control["fd_count"] == 0
    assert control["jobs"] == 14 and control["games"] == 14000
    assert control["flags"]["MTG_LA_START_ALPHA_PCT"] == alpha
    assert control["flags"]["MTG_DRAGONSTORM_T1_BLOOM_FRONT"] == "1"
    batch = (here / f"batch-{alpha}.out").read_text()
    assert "=== BATCH done (14 jobs, 14000 games) ===" in batch
    assert "[fd-diverge]" not in gzip.open(here / f"batch-{alpha}.err.gz", "rt").read()
    reported = {}
    for line in batch.splitlines():
        match = re.match(r"^([^:]+): played=1000 .*? units=(\d+) cpu=(\d+)$", line)
        if match:
            reported[match[1]] = (int(match[2]), int(match[3]))
    assert set(reported) == {j["name"] for j in jobs}
    rows = json.load(gzip.open(here / f"all-games-{alpha}.json.gz", "rt"))
    assert set(rows) == set(reported)
    with tarfile.open(here / f"wins-{alpha}.tar.gz") as archive:
        assert len(archive.getmembers()) == 28
        for job in jobs:
            name = job["name"]
            wins = archive.extractfile(f"wins/{name}.wins").read().decode().splitlines()
            units = archive.extractfile(f"wins/{name}.units").read().decode().splitlines()
            assert len(wins) == len(units) == 1000
            expected = {}
            for win, unit in zip(wins, units):
                seed, turn, digest = win.split()
                unit_seed, count = unit.split()
                assert seed == unit_seed
                expected[seed] = {"wt": int(turn), "digest": digest, "units": int(count)}
            assert len(expected) == 1000
            assert set(map(int, expected)) == set(range(job["seed"], job["seed"] + 1000))
            assert expected == rows[name]
            assert sum(row["units"] for row in expected.values()) == reported[name][0]
    rows_by_alpha[alpha] = rows
    costs[alpha] = {
        arm: (sum(reported[name][0] for name in reported if name.startswith("old_") == (arm == "old")),
              sum(reported[name][1] for name in reported if name.startswith("old_") == (arm == "old")))
        for arm in ("old", "a")
    }

assert rows_by_alpha["110"] == json.load(gzip.open(prior, "rt"))
assert analysis["baseline_differences"] == []
seeds = set(range(1524000, 1527000)) | set(range(1532000, 1536000))
assert matched(rows_by_alpha["110"], seeds) == (1, 2, 2, {1525305: 1, 1534607: -1, 1534904: 2})
assert matched(rows_by_alpha["126"], seeds) == (1, 1, 0, {1525305: 1, 1534607: -1})
assert matched(rows_by_alpha["126"], set(range(1535000, 1536000))) == (0, 0, 0, {})
changes = {}
for name in rows_by_alpha["110"]:
    for seed, old in rows_by_alpha["110"][name].items():
        new = rows_by_alpha["126"][name][seed]
        if old != new:
            changes[f"{name}:{seed}"] = {"old": old, "new": new}
assert changes == analysis["alpha_changes"]
assert len(changes) == 27
assert sum(v["old"]["wt"] != v["new"]["wt"] for v in changes.values()) == 1
assert sum(v["old"]["digest"] != v["new"]["digest"] for v in changes.values()) == 7
assert changes["bloom__Dragonstorm_1534000:1534904"]["new"]["wt"] == 7
assert costs["110"] == {"old": (16778618, 1379604), "a": (17167954, 1555572)}
assert costs["126"] == {"old": (16917637, 1408722), "a": (17335329, 1648891)}

recovery = here / "d8b0"
recovery_job = json.loads((recovery / "manifest.json").read_text())["jobs"]
assert len(recovery_job) == 1
assert recovery_job[0]["seed"] == 1525305
assert recovery_job[0]["depth"] == 8 and recovery_job[0]["budget_ms"] == 0
assert recovery_job[0]["ignore_play_profile"] is True
assert "=== BATCH done (1 jobs, 1 games) ===" in (recovery / "batch.out").read_text()
assert "[fd-diverge]" not in gzip.open(recovery / "batch.err.gz", "rt").read()
with tarfile.open(recovery / "wins.tar.gz") as archive:
    name = recovery_job[0]["name"]
    assert archive.extractfile(f"wins/{name}.wins").read().decode().strip() == "1525305 4 d2144c6238ea38fb"
    assert archive.extractfile(f"wins/{name}.units").read().decode().strip() == "1525305 7793"

print("verified: 28,000 raw rows, exact prior baseline, pooled tie, one recovery, zero FD and costs")
