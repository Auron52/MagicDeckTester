#!/usr/bin/env python3
"""Check the four-seed Mirrorwing fresh-hold ablation against its controls."""

import collections
import json
import re
from pathlib import Path

here = Path(__file__).resolve().parent
control = here.parent / "mirrorwing-current-coverage-wins-complete/mirrorwing-singlecontrol"
expected_binary = "427ae0c3ae757e313d3347a4f5f9be35370f133c255e4b3c7340e1748109659f"
jobs = json.loads((here / "manifest.json").read_text())["jobs"]
assert len(jobs) == 8
assert (here / "manifest.json").read_bytes() == (control / "manifest.json").read_bytes()
names = [j["name"] for j in jobs]
assert {j["seed"] for j in jobs} == {30024000, 30024003, 30024004, 30024008}
assert all(j["games"] == 1 for j in jobs)

job_pat = re.compile(r"^(\S+): played=(\d+) avg=([\d.]+) digest=([0-9a-f]+) ms=(\d+) units=(\d+) cpu=(\d+)")


def rows(path, expected_names=names):
    result = {}
    for line in path.read_text().splitlines():
        m = job_pat.match(line)
        if m:
            result[m[1]] = (int(m[2]), float(m[3]), m[4], int(m[6]))
    assert set(result) == set(expected_names), path
    return result


base = rows(control / "run.out")
modes = {
    "prune": ("run.out", "meta.json", "wins"),
    "prune_oracle": ("oracle.out", "oracle-meta.json", None),
    "fresh": ("fresh.out", "fresh-meta.json", "fresh-wins"),
    "fresh_oracle": ("fresh-oracle.out", "fresh-oracle-meta.json", None),
    "both": ("both.out", "both-meta.json", "both-wins"),
}
for mode, (out, meta_path, wins_dir) in modes.items():
    meta = json.loads((here / meta_path).read_text())
    assert meta["exit"] == 0 and meta["binary_sha256"] == expected_binary
    assert meta["flags"].get("MTG_MANA_PRUNE") == ("0" if mode in ("prune", "prune_oracle", "both") else None)
    assert meta["flags"].get("MTG_PAYSAC_FRESH_HOLD") == ("0" if mode in ("fresh", "fresh_oracle", "both") else None)
    actual = rows(here / out)
    for name in names:
        assert actual[name][:3] == base[name][:3], (mode, name)
        assert actual[name][3] == (base[name][3] if mode.startswith("prune") else
                                   rows(here / "fresh.out")[name][3]), (mode, name)
        if wins_dir:
            win = (here / wins_dir / f"{name}.wins").read_text().split()
            units = (here / wins_dir / f"{name}.units").read_text().split()
            baseline_win = (control / "wins" / f"{name}.wins").read_text().split()
            baseline_units = (control / "wins" / f"{name}.units").read_text().split()
            assert win == baseline_win
            assert int(units[1]) == actual[name][3]
            if mode == "prune":
                assert units == baseline_units
            else:
                assert int(units[1]) < int(baseline_units[1])

gap_pat = re.compile(r"^\[mana-oracle\] ENUM-GAP seed=(\d+) job=mirrorwing_dragon@(off|augideal)\S+")
for label, expected in (("oracle.err", 18), ("fresh-oracle.err", 0), ("both.err", 0)):
    counts = collections.Counter()
    for line in (here / label).read_text().splitlines():
        m = gap_pat.match(line)
        if m:
            assert int(m[1]) in {30024000, 30024003, 30024004, 30024008}
            counts[m[2]] += 1
    assert counts["off"] == counts["augideal"] == expected, (label, counts)
for label in ("run.err", "oracle.err", "fresh.err", "fresh-oracle.err", "both.err"):
    assert "[fd-diverge]" not in (here / label).read_text(), label

d8 = here / "d8b0-four"
d8_jobs = json.loads((d8 / "manifest.json").read_text())["jobs"]
assert len(d8_jobs) == 4
for job in d8_jobs:
    assert job["depth"] == 8 and job["budget_ms"] == 0 and job["ignore_play_profile"] is True
    assert job["seed"] in {30024000, 30024003, 30024004, 30024008}
d8_meta = json.loads((d8 / "meta.json").read_text())
assert d8_meta["binary_sha256"] == expected_binary
for label, reference in (("baseline", base), ("holdoff", rows(here / "fresh.out"))):
    assert d8_meta["runs"][label]["exit"] == 0
    assert d8_meta["runs"][label]["flags"].get("MTG_PAYSAC_FRESH_HOLD") == ("0" if label == "holdoff" else None)
    stderr = (d8 / f"{label}.err").read_text()
    assert stderr.count("depth=8 budget=0ms source=cli(--ignore-play-profile)") == 4
    assert "[fd-diverge]" not in stderr
    d8_rows = rows(d8 / f"{label}.out", [job["name"] for job in d8_jobs])
    for job in d8_jobs:
        name = job["name"]
        source_name = name.removesuffix("__d8b0")
        assert d8_rows[name] == reference[source_name]
        for ext, folder in (("wins", "wins" if label == "baseline" else "fresh-wins"),
                            ("units", "wins" if label == "baseline" else "fresh-wins")):
            assert (d8 / f"{label}-wins" / f"{name}.{ext}").read_text() == \
                   (here / folder / f"{source_name}.{ext}").read_text()
print("verified: five 8-game modes and eight exact d8/b0 rows; 18/0/0 oracle gap counts per arm")
