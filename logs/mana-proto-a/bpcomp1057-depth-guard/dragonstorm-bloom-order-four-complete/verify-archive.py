#!/usr/bin/env python3
"""Verify paired Dragonstorm Bloom-first focused receipts and trace."""
import gzip
import json
from pathlib import Path

root = Path(__file__).resolve().parent
expected = {
    1525305: {"old": (4, "1db78f009f54950c", 29954),
              "trial": (5, "617abd1977ed82ef", 36212),
              "bloom": (5, "617abd1977ed82ef", 36212)},
    1525413: {"old": (4, "e6dd84a21e861709", 15026),
              "trial": (5, "0d8c92ca96709aba", 58705),
              "bloom": (4, "e6dd84a21e861709", 976)},
    1534607: {"old": (5, "bb259f0b97515d5a", 20454),
              "trial": (4, "0ece83f46b34a5b2", 549),
              "bloom": (4, "0ece83f46b34a5b2", 549)},
    1534904: {"old": (7, "65e7f85dfebdb38d", 46753),
              "trial": (-1, "9c02c8132daa2c40", 36908),
              "bloom": (-1, "9c02c8132daa2c40", 36908)},
}
for name, arms in (("control", {"old", "trial"}), ("bloom", {"bloom"})):
    p = root / name
    jobs = json.loads((p / "manifest.json").read_text())["jobs"]
    assert len(jobs) == 4 * len(arms)
    assert f"BATCH done ({len(jobs)} jobs, {len(jobs)} games)" in (p / "batch.out").read_text()
    err = gzip.open(p / "batch.err.gz", "rt").read()
    assert "[fd]" not in err
    for j in jobs:
        arm = j["name"].split("__", 1)[0]
        assert arm in arms
        seed = j["seed"]
        assert j["game_index"] == seed
        wt, digest, units = expected[seed][arm]
        assert (p / "wins" / (j["name"] + ".wins")).read_text().strip() == f"{seed} {wt} {digest}"
        assert (p / "wins" / (j["name"] + ".units")).read_text().strip() == f"{seed} {units}"
p = root / "trace"
job = json.loads((p / "manifest.json").read_text())["jobs"][0]
assert (p / "wins" / (job["name"] + ".wins")).read_text().strip() == "1525413 4 e6dd84a21e861709"
err = gzip.open(p / "batch.err.gz", "rt").read()
assert "T1 d4 oppL=19 tc=-1 p=land=Dwarven Hold;Lotus Bloom,Lotus Bloom, fresh=0 after=19 tail=4" in err
assert "P4:243/0/0/1/4" in err
print("Dragonstorm Bloom-first archive verified: 12 exact controls/probes and T1 trace")
