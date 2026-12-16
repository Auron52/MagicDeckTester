#!/usr/bin/env python3
"""Verify Merfolk Turns game rows and selected mana oracle reports."""

import collections
import hashlib
import json
import re
from pathlib import Path

here = Path(__file__).resolve().parent
census = here.parent / "current-source-coverage-conv896-complete"
meta = json.loads((here / "meta.json").read_text())
assert meta["exit"] == 0
assert meta["binary_sha256"] == "427ae0c3ae757e313d3347a4f5f9be35370f133c255e4b3c7340e1748109659f"
assert meta["source_manifest_sha256"] == hashlib.sha256((census / "manifest.json").read_bytes()).hexdigest()
jobs = json.loads((here / "manifest.json").read_text())["jobs"]
assert [j["name"] for j in jobs] == ["merfolk_turns@off__g5000", "merfolk_turns@augideal__g5000"]
assert all(j["games"] == 10 and j["seed"] == 30005000 for j in jobs)

job_row = re.compile(r"^(\S+): played=(\d+) avg=([\d.]+) digest=([0-9a-f]+) ms=(\d+) units=(\d+) cpu=(\d+)")


def results(path):
    result = {}
    for line in path.read_text().splitlines():
        match = job_row.match(line)
        if match:
            result[match[1]] = (int(match[2]), float(match[3]), match[4], int(match[6]))
    return result


actual, published = results(here / "run.out"), results(census / "run.out")
assert len(actual) == 2
for job in jobs:
    name = job["name"]
    assert actual[name] == published[name]
    assert actual[name][0] == 10

wins = {}
for arm in ("off", "augideal"):
    rows = [line.split() for line in (here / "wins" / f"merfolk_turns@{arm}__g5000.wins").read_text().splitlines()]
    assert len(rows) == 10
    wins[arm] = {int(game) - 5000: (int(turn), digest) for game, turn, digest in rows}
    assert set(wins[arm]) == set(range(10))
assert wins["off"] == wins["augideal"]
saved = json.loads((here / "result.json").read_text())
assert saved["wins_by_gi"] == {
    str(gi): {"turn": turn, "digest": digest}
    for gi, (turn, digest) in wins["off"].items()
}

pat = re.compile(r"^\[mana-oracle\] (ORACLE-GAP|APPLY-DROP) seed=(\d+) "
                 r"job=merfolk_turns@(off|augideal)\S+ gi=(\d+) T(\d+)")
counts = collections.Counter()
for line in (here / "run.err").read_text().splitlines():
    match = pat.match(line)
    if match:
        cls, seed, arm, gi, turn = match.groups()
        gi, turn = int(gi), int(turn)
        assert int(seed) == 30005000 + gi
        counts[arm, cls, gi, turn] += 1
for arm in ("off", "augideal"):
    assert counts[arm, "ORACLE-GAP", 1, 4] == 4
    assert counts[arm, "ORACLE-GAP", 1, 5] == 48
    assert counts[arm, "APPLY-DROP", 1, 4] == 1
    for cls in ("ORACLE-GAP", "APPLY-DROP"):
        expected = [{
            "gi": gi, "turn": turn, "count": count,
            "native_win_turn": wins[arm][gi][0],
            "earlier_win_possible_from_decision": turn < wins[arm][gi][0],
        } for (a, c, gi, turn), count in sorted(counts.items()) if a == arm and c == cls]
        assert saved["gaps"][f"{arm}_{cls}"] == expected
assert len(counts) == 6 and wins["off"][1][0] == 5
print("verified: 20 matching game rows; 4 T4 and 48 T5 oracle gaps plus 1 T4 apply drop per arm")
