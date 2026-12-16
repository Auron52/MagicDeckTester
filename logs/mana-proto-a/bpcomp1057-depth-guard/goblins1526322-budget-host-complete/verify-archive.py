#!/usr/bin/env python3
"""Verify Goblins 1526322 source/flag ablation and the T2 search ledger."""
import gzip
import json
import re
from pathlib import Path

root = Path(__file__).resolve().parent
meta = json.loads((root / "meta.json").read_text())
assert meta["source_commit"] == "0a6b9372b2371c28c30c3f677edcad7a0ab05bbe"
assert meta["source_tree"] == "ba2209e4d61790b4f4ca259781cbf50ca12ef0b5"
assert meta["binary_sha256"] == "6f43175d7af1f30a2ae1920722e9773d2eda8376106276df4a6efcfee26a1be6"
assert meta["seed"] == 1526322
published = json.load(gzip.open(root.parent / "full-b24-1526000-complete" / "all-games.json.gz", "rt"))["Goblins"]
expected = {arm: published[arm]["1526322"] for arm in ("old", "trial")}

def receipt(folder, name, wt, digest, units):
    p = root / folder
    assert (p / f"{name}.wins").read_text().strip() == f"1526322 {wt} {digest}"
    assert (p / f"{name}.units").read_text().strip() == f"1526322 {units}"

def one_job(arm):
    folder = root / arm
    jobs = json.loads((folder / "manifest.json").read_text())["jobs"]
    assert len(jobs) == 1
    job = jobs[0]
    assert job["name"] == f"{arm}__Goblins_1526322"
    assert job["seed"] == job["game_index"] == 1526322 and job["games"] == 1
    assert job["deck"] == "decks/Goblins/Goblins.cod"
    assert job["profile"] == "decks/Goblins/Goblins.profile.json"
    assert job["flags"].get("MTG_MANA_SOLVER_AUGMENT", False) == (arm == "trial")
    row = expected[arm]
    for variant, wins_folder in (("p16", "p16wins"), ("fsw", "fswwins")):
        out = (folder / f"{variant}.out").read_text()
        err = gzip.open(folder / f"{variant}.err.gz", "rt").read()
        assert "=== BATCH done (1 jobs, 1 games) ===" in out
        assert "[fd-diverge]" not in err and "[fd]" not in err
        receipt(f"{arm}/{wins_folder}", job["name"], row["wt"], row["digest"], row["units"])
    return gzip.open(folder / "p16.err.gz", "rt").read(), gzip.open(folder / "fsw.err.gz", "rt").read()

old_p16, old_fsw = one_job("old")
a_p16, a_fsw = one_job("trial")
assert expected["old"]["wt"] == 3 and expected["trial"]["wt"] == 4
assert expected["old"]["units"] == 103185 and expected["trial"]["units"] == 109782

for err, used, last_units, last_win in ((old_p16, 47400, 46932, 3), (a_p16, 54002, 53534, 9)):
    line = next(x for x in err.splitlines() if x.startswith("[p16]") and " T2 sm=1 " in x)
    assert f"used={used} limit=54000 cd=" in line
    assert f"P2:{last_units}/0/0/2/{last_win}" in line
assert any(" T2 d2 " in x and "tail=3" in x for x in old_fsw.splitlines() if x.startswith("[fsw]"))
assert not any(" T2 d2 " in x and "tail=3" in x for x in a_fsw.splitlines() if x.startswith("[fsw]"))

def last_p2_enum(err):
    line = next(x for x in err.splitlines() if x.startswith("[p17]") and " T2 sm=1 " in x)
    fields = list(map(int, re.findall(r"P2:([0-9,]+)", line)[-1].split(",")))
    assert len(fields) == 44
    return fields[18 + 16]  # enum_charge, after 18 other ledger fields

assert last_p2_enum(old_p16) == 44054
assert last_p2_enum(a_p16) == 51118

folder = root / "ablate"
jobs = json.loads((folder / "manifest.json").read_text())["jobs"]
assert len(jobs) == 8
assert "=== BATCH done (8 jobs, 8 games) ===" in (folder / "batch.out").read_text()
assert "[fd-diverge]" not in gzip.open(folder / "batch.err.gz", "rt").read()
for job in jobs:
    name = job["name"]
    assert job["seed"] == job["game_index"] == 1526322 and job["games"] == 1
    if name.startswith("no_MTG_MANA_SOLVER_AUGMENT__"):
        row = expected["old"]
    else:
        row = expected["trial"]
    units = 109924 if name.startswith("no_MTG_AUGMENT_NO_PLAN_PRICE__") else row["units"]
    receipt("ablate/wins", name, row["wt"], row["digest"], units)
print("Verified exact Goblins controls, T2 capped search ledger, and eight ablations")
