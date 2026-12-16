#!/usr/bin/env python3
"""Check the archived Jumbo 1533316 ablation and scoped-work receipts."""

import gzip
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent
EXPECTED = {
    "p16-ablate": [("old", "4.0000", "2096691d60279be1", "5610"),
                   ("trial", "5.0000", "42cd7cc4cc5971ed", "19520"),
                   ("a_no_augment", "4.0000", "2096691d60279be1", "5610")],
    "behind2": [("trial", "5.0000", "42cd7cc4cc5971ed", "19520")],
}


def receipt(tag):
    jobs = json.loads((ROOT / f"{tag}-manifest.json").read_text())["jobs"]
    out = (ROOT / f"{tag}-batch.out").read_text()
    with gzip.open(ROOT / f"{tag}-batch.err.gz", "rt") as stream:
        err = stream.read()
    assert "=== BATCH done" in out and "[fd-diverge]" not in err, tag
    for job in jobs:
        assert f"{job['name']}: played=1" in out, (tag, job["name"])
    return jobs, out, err


for tag, rows in EXPECTED.items():
    jobs, out, err = receipt(tag)
    assert len(jobs) == len(rows), tag
    for job, (arm, avg, digest, units) in zip(jobs, rows):
        assert job["name"].startswith(arm), (tag, job["name"])
        assert re.search(rf"^{re.escape(job['name'])}: played=1 avg={avg} "
                         rf"digest={digest} .* units={units} ", out, re.M), (tag, job["name"])
    assert "T1 sm=0" in err, tag

_, _, p16 = receipt("p16-ablate")
assert re.search(r"T1 sm=0 used=5610 limit=18000 .*P4:5375/", p16), "old P4"
assert re.search(r"T1 sm=0 used=19306 limit=18000 .*P4:17783/", p16), "A P4"
assert p16.count("T1 sm=0 used=5610 limit=18000") == 2, "no-augment P4"


def p17_enum_charge(err, arm):
    line = next(x for x in err.splitlines() if f"[p17] j={arm}__" in x and " T1 " in x)
    fields = [int(x) for x in re.search(r" P4:([0-9,]+)", line).group(1).split(",")]
    # P17 starts with 18 counters; enum_charge is unitsite ordinal 16.
    return fields[18 + 16]


assert p17_enum_charge(p16, "old") == 5036
assert p17_enum_charge(p16, "trial") == 17530
assert p17_enum_charge(p16, "a_no_augment") == 5036


def scopes(tag):
    _, out, err = receipt(tag)
    assert "T1 sm=0" in err
    first_t1 = err.index("[p17]")
    rows = []
    for line in err[:first_t1].splitlines():
        m = re.search(r"\[gob-enum-scope\] t(\d+) phase=(\d+) depth=(\d+) "
                      r"key=([0-9a-f]+) bp=([^ ]+) visits=(\d+) no_plan=(\d+) "
                      r"cw=(\d+) cands=\[(.*)\]", line)
        if m:
            t, phase, depth, key, bp, visits, no_plan, cw, cands = m.groups()
            rows.append((int(t), int(phase), int(depth), key, bp,
                         int(visits), int(no_plan), int(cw), cands))
    return rows


for turn, expected in ((3, ((65, 639, 0), (72, 4939, 369))),
                       (4, ((185, 11037, 0), (164, 35371, 320)))):
    old = scopes(f"enumscope{turn}-old-solo")
    trial = scopes(f"enumscope{turn}-trial-solo")
    for arm, stats in zip((old, trial), expected):
        assert (len(arm), sum(r[5] for r in arm), sum(r[6] for r in arm)) == stats, turn
        assert all(r[0] == turn for r in arm), turn
    key = "f6167bae10ed04e9" if turn == 3 else "c8e50819fe26554a"
    o = next(r for r in old if r[3] == key)
    a = next(r for r in trial if r[3] == key)
    assert o[8] == a[8], (turn, "candidate lists differ")
    assert (o[5], a[5]) == ((128, 2104) if turn == 3 else (411, 1199)), turn

print("Jumbo 1533316 receipts and scoped work: PASS")
