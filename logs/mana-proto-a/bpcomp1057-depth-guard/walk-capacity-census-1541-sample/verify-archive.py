#!/usr/bin/env python3
"""Check walk census controls against the verified fresh population."""

import gzip
import json
from pathlib import Path
import re
import tarfile

here = Path(__file__).resolve().parent
fresh = here.parent / "full-alpha-bloom-1541000-complete"
published = json.load(gzip.open(fresh / "all-games.json.gz", "rt"))
decks = {"gods10": "Gods", "bloodsun10": "BloodSun", "gods1": "Gods",
         "bloodsun1": "BloodSun", "hydras1": "Hydras",
         "edf1": "EldraziDisplacerFlicker", "godsoff1": "Gods"}
expected = {
    "gods10": (151302, 151081, 221, 151302, 221),
    "bloodsun10": (93659, 79661, 13998, 93659, 13998),
    "gods1": (352751, 352751, 0, 352751, 0),
    "bloodsun1": (103907, 103907, 0, 103907, 0),
    "hydras1": (3423, 629, 2794, 569, 0),
    "edf1": (287, 101, 185, 56, 0),
}
for arm, (calls, zero, positive, raw_zero, board_over) in expected.items():
    log = (here / f"{arm}.err").read_text()
    line = re.search(r"^\[aug-walk-census\] (.+)$", log, re.M)
    margin = re.search(r"^\[aug-walk-margin\] (.+)$", log, re.M)
    assert line and margin, arm
    c = dict(re.findall(r"([a-z_]+)=(\d+)", line.group(1)))
    m = dict(re.findall(r"([a-z_]+)=(-?\d+)", margin.group(1)))
    assert tuple(int(c[k]) for k in ("calls", "zero", "positive")) == (calls, zero, positive), arm
    assert (int(m["raw_zero"]), int(m["board_over"])) == (raw_zero, board_over), arm
assert "[aug-walk-" not in (here / "godsoff1.err").read_text()

rows = 0
by_arm = {arm: 0 for arm in decks}
with tarfile.open(here / "rows.tar.gz", "r:gz") as tar:
    members = {member.name: member for member in tar.getmembers()}
    for name, member in members.items():
        if not name.endswith(".wins"):
            continue
        arm = name.split("/", 1)[0]
        gi, turn, digest = tar.extractfile(member).read().decode().split()
        units_name = name[:-5] + ".units"
        unit_gi, units = tar.extractfile(members[units_name]).read().decode().split()
        row = published[decks[arm]]["trial"][gi]
        assert unit_gi == gi and (int(turn), digest, int(units)) == (row["wt"], row["digest"], row["units"]), name
        rows += 1
        by_arm[arm] += 1
assert rows == 25 and by_arm == {"gods10": 10, "bloodsun10": 10,
                                  "gods1": 1, "bloodsun1": 1, "hydras1": 1,
                                  "edf1": 1, "godsoff1": 1}
print("walk capacity census archive: 25 exact rows and six census controls OK")
