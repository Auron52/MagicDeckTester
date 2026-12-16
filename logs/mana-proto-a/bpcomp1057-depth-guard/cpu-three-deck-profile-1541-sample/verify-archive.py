#!/usr/bin/env python3
"""Verify exact published game rows and retained CPU-sample receipts."""
from pathlib import Path
import gzip
import json
import re
import tarfile

root = Path(__file__).resolve().parent
fresh = root.parent / "full-alpha-bloom-1541000-complete"
meta = json.loads((root / "meta.json").read_text())
summary = json.loads((root / "summary.json").read_text())
published = json.loads((fresh / "result.json").read_text())
assert published["source_commit"] == meta["source_commit"]
assert published["source_tree"] == meta["source_tree"]
assert published["binary_sha256"] == meta["pgo_binary_sha256"]
assert meta["global_flags"] == {
    "MTG_BP_DEV_SEQ_ALL": "1", "MTG_DVS_DEFER_DEPTH_GUARD": "1",
    "MTG_AUGMENT_HASTE_SPLIT": "1", "MTG_EDF_EMPTY_M2_MIRROR": "1",
    "MTG_DRAGONSTORM_T1_BLOOM_FRONT": "1", "MTG_LA_START_ALPHA_PCT": "126",
    "MTG_FD_ORACLE": "1", "MTG_DUMP_UNITS": "1",
}
with gzip.open(fresh / "all-games.json.gz", "rt") as stream:
    all_games = json.load(stream)

def archive_rows(path):
    with tarfile.open(path, "r:gz") as tar:
        return {f.name: tar.extractfile(f).read().decode()
                for f in tar.getmembers() if f.isfile()}

rows = archive_rows(root / "rows.tar.gz")
row_re = re.compile(
    r"^(\S+): played=1 avg=([0-9.]+) digest=([0-9a-f]+) "
    r"ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$", re.M
)
checked = 0
for deck, arms in summary.items():
    for arm, expected in arms.items():
        tag = f"{deck}.{arm}"
        jobs = json.loads((root / f"{tag}.manifest.json").read_text())["jobs"]
        assert len(jobs) == expected["games"] == 10
        assert [j["seed"] for j in jobs] == meta["sample_seeds"]
        assert all(bool(j["flags"].get("MTG_MANA_SOLVER_AUGMENT", False)) == (arm == "trial") for j in jobs)
        output = {m.group(1): m for m in row_re.finditer((root / f"{tag}.out").read_text())}
        assert len(output) == 10
        cpu = units = 0
        for job in jobs:
            name = job["name"]
            gi, turn, digest = rows[f"{tag}/{name}.wins"].split()
            ugi, raw_units = rows[f"{tag}/{name}.units"].split()
            rec = all_games[deck][arm][str(job["seed"])]
            assert gi == ugi == str(job["seed"])
            assert (int(turn), digest, int(raw_units)) == (rec["wt"], rec["digest"], rec["units"]), (deck, arm, gi)
            m = output[name]
            assert int(float(m.group(2))) == rec["wt"] and int(m.group(4)) == rec["units"]
            cpu += int(m.group(5))
            units += int(m.group(4))
            checked += 1
        assert (cpu, units) == (expected["cpu_ms"], expected["units"])
        err = (root / f"{tag}.err").read_text()
        assert f"({expected['samples']} samples)" in err
        report = (root / f"{tag}.perf.report.txt").read_text()
        assert "Total Lost Samples: 0" in report
        with gzip.open(root / f"{tag}.perf.script.gz", "rt") as stream:
            samples = sum(" cpu-clock:u:" in line for line in stream)
        assert samples == expected["samples"]
        for field, symbol in (("walk_extra_pct", "manasolve::play::AugmentWalkExtra"),
                              ("ask_impl_pct", "manasolve::play::(anonymous namespace)::AskImpl")):
            values = re.findall(r"^\s*(\d+\.\d+)%\s+\d+\.\d+%\s+\[\.\] .*" + re.escape(symbol),
                                report, re.M)
            measured = float(values[0]) if values else 0.0
            assert measured == expected[field], (tag, field, measured)
assert checked == 60

enum_rows = archive_rows(root / "enum-rows.tar.gz")
for arm in ("old", "trial"):
    tag = f"UnpredictableCyclone.{arm}"
    jobs = json.loads((root / f"{tag}.manifest.json").read_text())["jobs"]
    for job in jobs:
        for suffix in ("wins", "units"):
            name = f"{tag}/{job['name']}.{suffix}"
            assert enum_rows[name] == rows[name]
    assert "odometer positions" in (root / f"{tag}.enum.err").read_text()
print("OK: 60 exact fresh-block game rows; six sample streams, zero lost; 20 exact Cyclone enum rows")
