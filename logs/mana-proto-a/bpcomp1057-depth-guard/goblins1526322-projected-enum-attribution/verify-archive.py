#!/usr/bin/env python3
"""Reconcile the Goblins projected-turn enumeration receipts."""

import gzip
import json
import re
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parent
META = json.loads((ROOT / "meta.json").read_text())
assert META["source_commit"] == "289ae99ee2e83d14c7efb1830cb5c32d328b8fa5"
assert META["release_binary_sha256"] == "325745aa4e103b1178089ffb954d05e0a7b003509aa0d7150318b0931117aca6"
paired = json.loads((ROOT / "paired-manifest.json").read_text())
assert [j["name"] for j in paired["jobs"]] == ["old__Goblins_1526322", "trial__Goblins_1526322"]
for name, index in (("old", 0), ("trial", 1)):
    single = json.loads((ROOT / f"{name}-manifest.json").read_text())
    assert single["jobs"] == [paired["jobs"][index]]

for stem in ("t2-exact", "t3-exact", "old-reenum", "trial-reenum", "cache-mode0", "cache-mode2"):
    out = (ROOT / f"{stem}.out").read_text()
    err = gzip.open(ROOT / f"{stem}.err.gz", "rt").read()
    assert "fd-diverge" not in err, stem
    arms = ("old", "trial") if stem in ("t2-exact", "t3-exact", "cache-mode0", "cache-mode2") else (stem.split("-")[0],)
    assert f"=== BATCH done ({len(arms)} jobs, {len(arms)} games) ===" in out, stem
    for arm in arms:
        if stem == "cache-mode0":
            turn, digest, units = ("3.0000", "3c2030e99fbfde37", "21444" if arm == "old" else "21552")
        else:
            turn, digest, units = ("3.0000", "3c2030e99fbfde37", "103185") if arm == "old" else ("4.0000", "b95f67a257af89bc", "109782")
        line = next(l for l in out.splitlines() if l.startswith(f"{arm}__Goblins_1526322:"))
        assert f"avg={turn}" in line and f"digest={digest}" in line and f"units={units}" in line, (stem, line)
        assert f"[win] job={arm}__Goblins_1526322 gi=1526322 wt={turn[0]}" in err, stem

PAT = re.compile(r"\[gob-enum-scope\] t(\d+) phase=(\d+) depth=(\d+) key=([0-9a-f]+) bp=(\d+):([0-9a-f]{32}) visits=(\d+) no_plan=(\d+) cw=(\d+) cands=\[([^\]]*)\]")


def decision_rows(stem, turn):
    err = gzip.open(ROOT / f"{stem}.err.gz", "rt").read()
    old, trial = err.split("[win] job=old__Goblins_1526322", 1)
    result = {}
    for arm, blob in (("old", old), ("trial", trial)):
        start = next(m.end() for m in re.finditer(r"\[p16\][^\n]* T1 [^\n]*\n", blob))
        end = next(m.start() for m in re.finditer(r"\[p16\][^\n]* T2 ", blob))
        result[arm] = [
            {"turn": int(m[1]), "dedup": m[4], "bp": m[6], "raw": int(m[7]),
             "credit": int(m[8]), "cw": int(m[9]), "cands": m[10]}
            for m in PAT.finditer(blob[start:end]) if int(m[1]) == turn
        ]
    return result


t2 = decision_rows("t2-exact", 2)
for arm in ("old", "trial"):
    rows = t2[arm]
    assert len(rows) == 56 and sum(r["raw"] - r["credit"] for r in rows if r["cw"]) == 31, arm

t3 = decision_rows("t3-exact", 3)
expected = {"old": (4844, 4646, 44054, 0), "trial": (4465, 4396, 81854, 30736)}
counts = {}
for arm, (all_n, cw_n, raw, credit) in expected.items():
    rows = t3[arm]
    cw = [r for r in rows if r["cw"]]
    assert (len(rows), len(cw), sum(r["raw"] for r in cw), sum(r["credit"] for r in cw)) == (all_n, cw_n, raw, credit), arm
    assert all(r["bp"] != "0" * 32 for r in cw), arm
    assert max(Counter(r["bp"] for r in cw).values()) == 275, arm
    counts[arm] = Counter()
    for r in cw:
        counts[arm][r["dedup"]] += r["raw"] - r["credit"]
old, trial = counts["old"], counts["trial"]
common = old.keys() & trial.keys()
old_only = old.keys() - trial.keys()
trial_only = trial.keys() - old.keys()
assert (len(common), len(old_only), len(trial_only)) == (98, 189, 107)
assert (sum(trial[k] - old[k] for k in common), sum(trial[k] for k in trial_only), sum(old[k] for k in old_only)) == (-22623, 42439, 12752)
assert 51118 - 44054 == 7064 == -22623 + 42439 - 12752

for arm, same_n, same_odo, why_n, why_odo, hits, misses in (
    ("old", 8264, 79962, 7949, 78588, 11829, 3894),
    ("trial", 7443, 142404, 7290, 141688, 11314, 3668),
):
    err = gzip.open(ROOT / f"{arm}-reenum.err.gz", "rt").read()
    assert f"repeat_same_key={same_n} odo={same_odo}" in err, arm
    assert f"REPEAT why=0x230 n={why_n} odo={why_odo}" in err, arm
    assert f"[bp-enum] hits={hits} misses={misses} clears=0" in err, arm

for mode, hits, misses in (("0", 37772, 8482), ("2", 38382, 8231)):
    err = gzip.open(ROOT / f"cache-mode{mode}.err.gz", "rt").read()
    assert f"[bp-enum] hits={hits} misses={misses} clears=0" in err, mode

print("OK: exact Goblins rows; T2 31/31; projected T3 44054 vs (81854-30736)=51118; 7064 gap; cache census/ablation")
