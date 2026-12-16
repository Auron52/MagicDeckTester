#!/usr/bin/env python3
"""Verify the paired 210-game once-per-key price screen."""

import gzip
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent
manifest = json.loads((ROOT / "manifest.json").read_text())
names = [job["name"] for job in manifest["jobs"]]
assert len(names) == len(set(names)) == 210
assert all(job["games"] == 1 for job in manifest["jobs"])

def read_mode(mode):
    out = (ROOT / f"{mode}.out").read_text()
    err = gzip.open(ROOT / f"{mode}.err.gz", "rt").read()
    assert "=== BATCH done (210 jobs, 210 games) ===" in out, mode
    assert "fd-diverge" not in err, mode
    rows = {}
    for line in out.splitlines():
        m = re.match(r"([^:]+): played=(\d+) avg=([\d.]+) digest=([0-9a-f]+)"
                     r" ms=(\d+) units=(\d+) cpu=(\d+)(?: .*)?$", line)
        if m:
            name, played, avg, digest, ms, units, cpu = m.groups()
            assert name not in rows, (mode, name)
            rows[name] = (int(played), float(avg), digest, int(units))
    assert set(rows) == set(names), (mode, len(rows), sorted(set(names) - set(rows))[:8])
    assert all(row[0] == 1 for row in rows.values()), mode
    return rows, err

results = {}
baselines = {}
for prefix, label in (("", "older_flags"), ("combined-", "combined_flags")):
    off, off_err = read_mode(prefix + "off")
    once, once_err = read_mode(prefix + "once")
    baselines[label] = off
    earlier = [name for name in names if once[name][1] < off[name][1]]
    later = [name for name in names if once[name][1] > off[name][1]]
    same_turn_diff = [name for name in names if once[name][1] == off[name][1]
                      and once[name][2] != off[name][2]]
    assert "[bp-repeat-price-once]" not in off_err, label
    assert "[bp-repeat-price-once]" in once_err, label
    results[label] = {"games": len(names), "earlier": earlier, "later": later,
                      "same_turn_digest_changes": same_turn_diff}
assert len(results["older_flags"]["earlier"]) == 15
assert len(results["combined_flags"]["earlier"]) == 14
for value in results.values():
    assert value["later"] == ["a_default__EldraziDisplacerFlicker_1525080"]
    assert value["same_turn_digest_changes"] == []
assert "a_default__Goblins_1526322" in results["combined_flags"]["earlier"]
assert "a_default__Dragonstorm_1525305" in results["combined_flags"]["earlier"]
assert "a_default__JumboCactuar_1533316" not in results["combined_flags"]["earlier"]
changed_baseline = [name for name in names if baselines["older_flags"][name]
                    != baselines["combined_flags"][name]]
assert set(changed_baseline) == {
    "a_default__JumboCactuar_1533316", "a_default__EldraziDisplacerFlicker_1524848",
    "a_default__EldraziDisplacerFlicker_1525273", "a_default__EldraziDisplacerFlicker_1534977",
}
print(json.dumps(results, indent=2))
