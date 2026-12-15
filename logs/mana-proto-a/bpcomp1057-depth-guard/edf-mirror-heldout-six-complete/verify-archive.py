#!/usr/bin/env python3
"""Recompute the EDF mirror held-out result from archived raw game rows."""

import gzip
import hashlib
import json
import re
import tarfile
from pathlib import Path


HERE = Path(__file__).resolve().parent
BASE = HERE.parent
BLOCKS = {
    1524000: "full-complete",
    1525000: "full-b24-1525000-complete",
    1526000: "full-b24-1526000-complete",
    1532000: "full-shipped-1532000-complete",
    1533000: "full-shipped-1533000-complete",
    1534000: "full-shipped-1534000-complete",
}


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def raw_members(path):
    with tarfile.open(path, "r:gz") as stream:
        return {entry.name: stream.extractfile(entry).read().decode()
                for entry in stream.getmembers() if entry.isfile()}


def score(turn):
    return turn if turn > 0 else 9


def main():
    result = json.loads((HERE / "result.json").read_text())
    meta = json.loads((HERE / "meta.json").read_text())
    manifest = json.loads((HERE / "manifest.json").read_text())
    raw = raw_members(HERE / "wins.tar.gz")
    assert meta["engine_exit"] == 0 and result["status"] == "COMPLETE"
    assert sha256(HERE / "manifest.json") == result["manifest_sha256"]
    assert len(manifest["jobs"]) == 600 and len(raw) == 1200
    mirror = {}
    for job in manifest["jobs"]:
        name = job["name"]
        wins = raw[f"wins/{name}.wins"].splitlines()
        units = raw[f"wins/{name}.units"].splitlines()
        assert len(wins) == len(units) == job["games"] == 10
        assert job["flags"]["MTG_EDF_EMPTY_M2_MIRROR"] is True
        assert hashlib.sha256(raw[f"wins/{name}.wins"].encode()).hexdigest() == result["job_checksums"][name]["wins_sha256"]
        assert hashlib.sha256(raw[f"wins/{name}.units"].encode()).hexdigest() == result["job_checksums"][name]["units_sha256"]
        for offset, (win, unit) in enumerate(zip(wins, units)):
            seed, turn, digest = win.split()
            unit_seed, count = unit.split()
            assert seed == unit_seed and int(seed) == job["seed"] + offset
            assert int(seed) not in mirror
            mirror[int(seed)] = (int(turn), digest, int(count))
    assert len(mirror) == result["games"] == 6000

    printed = {}
    row_re = re.compile(r"^(\S+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$")
    for line in (HERE / "batch.out").read_text().splitlines():
        match = row_re.fullmatch(line)
        if match:
            name, games, units, cpu = match.groups()
            assert name not in printed
            printed[name] = (int(games), int(units), int(cpu))
    assert set(printed) == {job["name"] for job in manifest["jobs"]}
    for job in manifest["jobs"]:
        name = job["name"]
        count = sum(mirror[seed][2] for seed in range(job["seed"], job["seed"] + 10))
        assert printed[name][:2] == (10, count)

    cpu_re = re.compile(r"^\[mana-play\] job=(\S+) gi=(\d+) seed=(\d+) .*?game_ns=(\d+) ggi=(\d+) wt=(-?\d+) fp=(\d+)")
    fd_re = re.compile(r"^\[fd-diverge\] seed=(\d+) job=(\S+)")
    cpu_rows = {}
    fd_mirror = set()
    with gzip.open(HERE / "batch.err.gz", "rt", errors="replace") as stream:
        for line in stream:
            match = cpu_re.match(line)
            if match:
                name, gi, seed, ns, ggi, turn, fp = match.groups()
                seed = int(seed)
                assert name in printed and seed == int(ggi) and seed not in cpu_rows
                assert mirror[seed][0] == int(turn)
                cpu_rows[seed] = int(ns)
            match = fd_re.match(line)
            if match:
                seed, name = match.groups()
                assert name in printed
                fd_mirror.add(int(seed))
    assert set(cpu_rows) == set(mirror)
    assert sum(cpu_rows.values()) == result["mirror_cpu_ns"]
    assert sorted(fd_mirror) == result["fd_mirror"]

    old_turns = {}
    changed = []
    later = []
    pooled = [0, 0, 0]
    fd_baseline = {"old": set(), "trial": set()}
    for block, archive in BLOCKS.items():
        published_path = BASE / archive / "all-games.json.gz"
        assert sha256(published_path) == result["published_all_games_sha256"][str(block)]
        with gzip.open(published_path, "rt") as stream:
            published = json.load(stream)["EldraziDisplacerFlicker"]
        old, trial = published["old"], published["trial"]
        assert len(old) == len(trial) == 1000
        with gzip.open(BASE / archive / "batch.err.gz", "rt", errors="replace") as stream:
            for line in stream:
                match = fd_re.match(line)
                if match:
                    seed, name = match.groups()
                    arm = name.split("__", 1)[0]
                    if arm in fd_baseline and name.startswith(arm + "__EldraziDisplacerFlicker_"):
                        fd_baseline[arm].add(int(seed))
        row = result["blocks"][str(block)]
        earlier_old, later_old, earlier_a, later_a = [], [], [], []
        digest_changed = units_changed = net = 0
        for seed in range(block, block + 1000):
            turn, digest, units = mirror[seed]
            old_row, a_row = old[str(seed)], trial[str(seed)]
            old_turns[seed] = old_row["wt"]
            delta = score(turn) - score(old_row["wt"])
            net += delta
            if delta < 0:
                earlier_old.append(seed)
            elif delta > 0:
                later_old.append(seed)
            a_delta = score(turn) - score(a_row["wt"])
            if a_delta < 0:
                earlier_a.append(seed)
            elif a_delta > 0:
                later_a.append(seed)
            digest_changed += digest != a_row["digest"]
            units_changed += units != a_row["units"]
        assert row["earlier_vs_old"] == len(earlier_old)
        assert row["later_vs_old"] == len(later_old)
        assert row["net_turns_vs_old"] == net
        assert row["earlier_vs_A"] == earlier_a and row["later_vs_A"] == later_a
        assert row["digest_changed_vs_A"] == digest_changed
        assert row["units_changed_vs_A"] == units_changed
        assert row["later_seeds_vs_old"] == later_old
        pooled[0] += len(earlier_old)
        pooled[1] += len(later_old)
        pooled[2] += net
        changed.extend(earlier_a + later_a)
        later.extend(later_old)
    assert pooled == [result["pooled_earlier_vs_old"], result["pooled_later_vs_old"],
                      result["pooled_net_turns_vs_old"]]
    assert sorted(changed) == result["mirror_vs_A_changed_win_turn_seeds"]
    assert sorted(later) == result["mirror_later_vs_old_seeds"]
    assert sorted(fd_baseline["old"]) == result["fd_old"]
    assert sorted(fd_baseline["trial"]) == result["fd_A"]
    assert sorted(fd_mirror - fd_baseline["old"] - fd_baseline["trial"]) == result["fd_mirror_only"]

    d8meta = json.loads((HERE / "d8/meta.json").read_text())
    d8manifest = json.loads((HERE / "d8/manifest.json").read_text())
    d8raw = raw_members(HERE / "d8/wins.tar.gz")
    assert d8meta["engine_exit"] == 0 and len(d8manifest["jobs"]) == 5
    assert len(d8raw) == 10
    assert sorted(job["seed"] for job in d8manifest["jobs"]) == sorted(later)
    for job in d8manifest["jobs"]:
        name = job["name"]
        seed, turn, digest = d8raw[f"wins/{name}.wins"].split()
        unit_seed, units = d8raw[f"wins/{name}.units"].split()
        assert seed == unit_seed == str(job["seed"])
        assert d8meta["rows"][name] == {"wt": int(turn), "digest": digest,
                                       "units": int(units),
                                       "old_play_wt": old_turns[int(seed)],
                                       "recovers": score(int(turn)) <= score(old_turns[int(seed)])}
        assert d8meta["rows"][name]["recovers"]
    assert d8meta["fd_lines"] == 0
    assert "[fd-diverge]" not in gzip.open(HERE / "d8/batch.err.gz", "rt").read()
    print("PASS: 6,000 EDF play rows and five exact depth-8 rows match archive")


if __name__ == "__main__":
    main()
