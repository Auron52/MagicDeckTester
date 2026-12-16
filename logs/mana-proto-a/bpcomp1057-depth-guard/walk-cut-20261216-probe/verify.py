#!/usr/bin/env python3
"""Verify the small Release walk-cut probe against the published sample rows."""
from pathlib import Path
import csv
import io
import re
import tarfile

HERE = Path(__file__).resolve().parent
PRIOR = HERE.parent / "cpu-three-deck-profile-1541-sample" / "rows.tar.gz"


def files(path):
    with tarfile.open(path) as archive:
        return {m.name: archive.extractfile(m).read() for m in archive if m.isfile()}


run = files(HERE / "runs.tar.gz")
prior = files(PRIOR)
expected_cpu = {
    "cut0": 2149, "cut1": 2192,
    "cyclone0": 21943, "cyclone1": 20759,
    "cyclone-repeat0": 21724, "cyclone-repeat1": 20838,
    "Gods0": 30663, "Gods1": 30702,
    "BloodSun0": 61549, "BloodSun1": 62445,
}
for folder, cpu in expected_cpu.items():
    out = run[f"{folder}/batch.out"].decode()
    assert "=== BATCH done" in out, folder
    assert sum(map(int, re.findall(r"\bcpu=(\d+)", out))) == cpu, folder
    assert b"[fd-diverge]" not in run[f"{folder}/batch.err"], folder

for deck, folder in (("Gods", "Gods"), ("BloodSun", "BloodSun"),
                     ("UnpredictableCyclone", "cyclone")):
    rows = [n for n in run if n.startswith(f"{folder}0/wins/") and n.endswith((".wins", ".units"))]
    assert len(rows) == 20, (deck, len(rows))
    for name in rows:
        tail = name.split("/wins/", 1)[1]
        assert run[name] == run[f"{folder}1/wins/{tail}"], name
        assert run[name] == prior[f"{deck}.trial/{tail}"], name

for mode in (0, 1):
    rows = [n for n in run if n.startswith(f"cyclone-repeat{mode}/wins/")
            and n.endswith((".wins", ".units"))]
    assert len(rows) == 20, len(rows)
    for name in rows:
        tail = name.split("/wins/", 1)[1]
        assert run[name] == run[f"cyclone{mode}/wins/{tail}"], name

for mode in (0, 1):
    out = run[f"cut{mode}/batch.out"].decode()
    assert "avg=7.0000 digest=5fd39a5667e61cd5" in out, mode
    assert "units=77389" in out, mode
    rows = list(csv.DictReader((x for x in io.StringIO(run[f"cut{mode}/census.csv"].decode())
                                if not x.startswith("#")), delimiter="\t"))
    turn6 = next(r for r in rows if r["turn"] == "6")
    assert {k: turn6[k] for k in ("units", "u_enum_charge", "u_fs_bp_wave", "enum_emitted")} == {
        "units": "18276", "u_enum_charge": "11109", "u_fs_bp_wave": "208", "enum_emitted": "2439"
    }, mode
    assert turn6["enum_enter"] == ("25202" if mode == 0 else "19534"), mode

print("walk-cut probe archive verified")
