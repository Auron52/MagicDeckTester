#!/usr/bin/env python3
"""Independently reconcile the seven-block matched Dragonstorm replay."""
import gzip
import json
import re
from pathlib import Path

root = Path(__file__).resolve().parent
parent = root.parent
published = {
    1524000: "full-complete",
    1525000: "full-b24-1525000-complete",
    1526000: "full-b24-1526000-complete",
    1532000: "full-shipped-1532000-complete",
    1533000: "full-shipped-1533000-complete",
    1534000: "full-shipped-1534000-complete",
}
blocks = list(published) + [1535000]
meta = json.loads((root / "meta.json").read_text())
assert meta["source_commit"] == "0a6b9372b2371c28c30c3f677edcad7a0ab05bbe"
assert meta["source_tree"] == meta["pgo_src_tree"] == "ba2209e4d61790b4f4ca259781cbf50ca12ef0b5"
assert meta["pgo_trained_on"] == "suite"
assert meta["binary_sha256"] == "6f43175d7af1f30a2ae1920722e9773d2eda8376106276df4a6efcfee26a1be6"
assert meta["global_flags"]["MTG_DRAGONSTORM_T1_BLOOM_FRONT"] == "1"
assert meta["threads"] == 32
manifest = json.loads((root / "manifest.json").read_text())
assert manifest["same_seed_inflight"] == 0
jobs = manifest["jobs"]
assert len(jobs) == 14
expected_names = {f"{arm}__Dragonstorm_{base}" for arm in ("old_bloom", "bloom") for base in blocks}
assert {j["name"] for j in jobs} == expected_names
assert "=== BATCH done (14 jobs, 14000 games) ===" in (root / "batch.out").read_text()
err = gzip.open(root / "batch.err.gz", "rt").read()
assert "[fd-diverge]" not in err and "[fd]" not in err

line_re = re.compile(r"^(old_bloom|bloom)__Dragonstorm_(\d+): played=(\d+) avg=([\d.]+) digest=([0-9a-f]+) ms=(\d+) units=(\d+) cpu=(\d+)$")
batch = {}
for line in (root / "batch.out").read_text().splitlines():
    m = line_re.match(line)
    if m:
        arm, base, n, avg, digest, ms, units, cpu = m.groups()
        name = f"{arm}__Dragonstorm_{base}"
        assert name not in batch
        batch[name] = {"played": int(n), "avg": float(avg), "units": int(units), "cpu": int(cpu)}
assert batch.keys() == expected_names

all_games = json.load(gzip.open(root / "all-games.json.gz", "rt"))
assert all_games.keys() == expected_names

def raw(name):
    wins = {int(seed): row for seed, row in all_games[name].items()}
    assert all(set(row) == {"wt", "digest", "units"} for row in wins.values())
    return wins

def score(wt):
    return 9 if wt < 0 else wt

def changes(old, new):
    assert old.keys() == new.keys()
    return {s: (old[s]["wt"], new[s]["wt"]) for s in old if old[s]["wt"] != new[s]["wt"]}

rows = {}
for job in jobs:
    name = job["name"]
    base = job["seed"]
    assert job["game_index"] == base
    assert job["games"] == batch[name]["played"] == 1000
    assert job["deck"] == "decks/Dragonstorm/Dragonstorm.cod"
    assert job["profile"] == "decks/Dragonstorm/Dragonstorm.profile.json"
    assert job["max_turns"] == 8 and job["starting_life"] == 20 and job["opponent_heads"] == 1
    assert job["flags"]["MTG_MANA_SOLVER_PLAY"] is False
    assert job["flags"].get("MTG_MANA_SOLVER_AUGMENT", False) == name.startswith("bloom__")
    rows[name] = raw(name)
    assert rows[name].keys() == set(range(base, base + 1000))
    assert sum(x["units"] for x in rows[name].values()) == batch[name]["units"]

all_old, all_new, all_default_old, all_default_a = {}, {}, {}, {}
for base, folder in published.items():
    pub = json.load(gzip.open(parent / folder / "all-games.json.gz", "rt"))["Dragonstorm"]
    old = {int(s): x for s, x in pub["old"].items()}
    trial = {int(s): x for s, x in pub["trial"].items()}
    old_on = rows[f"old_bloom__Dragonstorm_{base}"]
    a_on = rows[f"bloom__Dragonstorm_{base}"]
    assert old.keys() == trial.keys() == old_on.keys() == a_on.keys()
    all_old.update(old_on)
    all_new.update(a_on)
    all_default_old.update(old)
    all_default_a.update(trial)

assert changes(all_default_a, all_new) == {1525413: (5, 4), 1526060: (7, 6)}
assert changes(all_default_old, all_old) == {1526060: (7, 6)}
assert changes(all_old, all_new) == {1525305: (4, 5), 1534607: (5, 4), 1534904: (7, -1)}
assert changes(rows["old_bloom__Dragonstorm_1535000"], rows["bloom__Dragonstorm_1535000"]) == {}
assert sum(score(all_new[s]["wt"]) - score(all_old[s]["wt"]) for s in all_new) == 2

old_cpu = sum(batch[f"old_bloom__Dragonstorm_{base}"]["cpu"] for base in published)
a_cpu = sum(batch[f"bloom__Dragonstorm_{base}"]["cpu"] for base in published)
assert (old_cpu, a_cpu) == (1160336, 1310292)
assert sum(batch[f"old_bloom__Dragonstorm_{base}"]["cpu"] for base in blocks) == 1386396
assert sum(batch[f"bloom__Dragonstorm_{base}"]["cpu"] for base in blocks) == 1539687

recovery = root / "d8b0"
recovery_jobs = json.loads((recovery / "manifest.json").read_text())["jobs"]
assert {j["seed"] for j in recovery_jobs} == {1525305, 1534904}
assert "=== BATCH done (2 jobs, 2 games) ===" in (recovery / "batch.out").read_text()
assert "[fd-diverge]" not in gzip.open(recovery / "batch.err.gz", "rt").read()
for job in recovery_jobs:
    seed = job["seed"]
    assert job["depth"] == 8 and job["budget_ms"] == 0 and job["ignore_play_profile"] is True
    assert job["flags"] == next(j["flags"] for j in jobs if j["name"] == f"bloom__Dragonstorm_{seed // 1000 * 1000}")
    wt = {1525305: 4, 1534904: 7}[seed]
    name = job["name"]
    expected_digest = {1525305: "d2144c6238ea38fb", 1534904: "65e7f85dfebdb38d"}[seed]
    expected_units = {1525305: 7793, 1534904: 5982}[seed]
    assert (recovery / "wins" / f"{name}.wins").read_text().strip() == f"{seed} {wt} {expected_digest}"
    assert (recovery / "wins" / f"{name}.units").read_text().strip() == f"{seed} {expected_units}"
print("Verified 14 exact 1,000-game jobs, two depth-8 recoveries, fresh tie, zero FD, and matched CPU totals")
