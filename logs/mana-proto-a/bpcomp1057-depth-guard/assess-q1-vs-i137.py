#!/usr/bin/env python3
"""Assess guard-on q1 against frozen i137 on the exact same 880 jobs.

Use --self-test to rederive the archived guard-off candidate's published q1
changes before using this on the pending guard-on run.
"""

import argparse
import gzip
import hashlib
import json
import re
from collections import Counter, defaultdict
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
S8 = Path("/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8")
BASE = ROOT / "logs/mana-proto-a/fresh1049-complete"
OLD_Q1 = ROOT / "logs/mana-proto-a/bpcomp1057-q1"
NEW_Q1 = S8 / "bpcomp1057-dg-q1-1065"
MANIFEST_SHA = "30ee35a5128312f92be8109ce9688d982c93254588c645c6f333c59655248523"
NEW_BINARY_SHA = "bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4"


def load_games(path):
    with gzip.open(path, "rt") as f:
        return json.load(f)


def job_cpu(path):
    rows = {}
    for line in path.read_text().splitlines():
        m = re.fullmatch(r"(\S+): played=(\d+) .* cpu=(\d+)", line)
        if m:
            assert m[1] not in rows
            rows[m[1]] = (int(m[2]), int(m[3]))
    return rows


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args()
    run = OLD_Q1 if args.self_test else NEW_Q1
    manifest_bytes = (run / "manifest.json").read_bytes()
    assert hashlib.sha256(manifest_bytes).hexdigest() == MANIFEST_SHA
    jobs = json.loads(manifest_bytes)["jobs"]
    assert len(jobs) == 880 and sum(j["games"] for j in jobs) == 8800
    if not args.self_test:
        meta = json.loads((run / "meta.json").read_text())
        assert meta["status"] == "COMPLETE" and meta["engine_exit"] == 0
        assert meta["complete_jobs"] == 880 and meta["binary_sha256"] == NEW_BINARY_SHA
        assert meta["guard"] == 1
        assert json.loads((run / "result.json").read_text())["status"] == "COMPLETE"
    base, now = load_games(BASE / "all-games.json.gz"), load_games(run / "all-games.json.gz")
    cpu = job_cpu(run / "batch.out")
    assert len(cpu) == len(jobs)
    totals = defaultdict(lambda: defaultdict(Counter))
    rows = defaultdict(lambda: defaultdict(dict))
    changed, same_turn_digest_changed = [], []
    for j in jobs:
        arm, rest = j["name"].split("__", 1)
        deck = rest.rsplit("_fresh_c", 1)[0]
        assert cpu[j["name"]][0] == j["games"]
        c = totals[deck][arm]
        c["candidate_job_cpu_ms"] += cpu[j["name"]][1]
        for seed in range(j["game_index"], j["game_index"] + j["games"]):
            key = str(seed)
            a, b = base[deck][arm][key], now[deck][arm][key]
            assert key not in rows[deck][arm]
            assert all(k in b for k in ("wt", "digest", "units"))
            rows[deck][arm][key] = (a, b)
            c["games"] += 1
            c["i137_units"] += int(a["units"])
            c["candidate_units"] += int(b["units"])
            c["i137_game_cpu_ns"] += int(a["cpu_ns"])
            aw, bw = int(a["wt"]), int(b["wt"])
            score = lambda wt: wt if wt > 0 else 9
            if score(aw) != score(bw):
                kind = "improved" if score(bw) < score(aw) else "worsened"
                c[kind] += 1
                changed.append({"deck": deck, "arm": arm, "seed": seed, "kind": kind,
                                "baseline_wt": aw, "candidate_wt": bw,
                                "baseline_units": int(a["units"]), "candidate_units": int(b["units"])})
            elif a["digest"] != b["digest"]:
                c["same_score_digest_changed"] += 1
                same_turn_digest_changed.append({"deck": deck, "arm": arm, "seed": seed})
    assert sum(c["games"] for arms in totals.values() for c in arms.values()) == 8800
    paired = {}
    for deck, arms in rows.items():
        assert set(arms["old"]) == set(arms["trial"])
        score = lambda wt: int(wt) if int(wt) > 0 else 9
        paired[deck] = {
            "i137_delta_sum": sum(score(arms["trial"][s][0]["wt"]) - score(arms["old"][s][0]["wt"]) for s in arms["old"]),
            "candidate_delta_sum": sum(score(arms["trial"][s][1]["wt"]) - score(arms["old"][s][1]["wt"]) for s in arms["old"]),
        }
    by_arm = {}
    for arm in ("old", "trial"):
        by_arm[arm] = dict(sum((totals[d][arm] for d in totals), Counter()))
    result = {"status": "COMPLETE", "baseline": "fresh1049 frozen i137, identical 880 q1 jobs",
              "candidate": "guard-off archived q1" if args.self_test else "guard-on q1",
              "binary_sha256": (json.loads((OLD_Q1 / "result.json").read_text())["candidate_binary_sha256"]
                                if args.self_test else NEW_BINARY_SHA),
              "changed_win_turns": changed, "same_turn_digest_changed": same_turn_digest_changed,
              "by_arm": by_arm, "decks": {d: {arm: dict(c) for arm, c in arms.items()} | paired[d]
                                     for d, arms in sorted(totals.items())}}
    if args.self_test:
        published = json.loads((OLD_Q1 / "result.json").read_text())
        rank = lambda r: (r["deck"], r["arm"], r["seed"])
        assert sorted(changed, key=rank) == sorted(published["changed_win_turns"], key=rank)
        for arm in ("old", "trial"):
            for mine, old in (("i137_units", "old_units"), ("candidate_units", "new_units"),
                              ("i137_game_cpu_ns", "old_cpu_ns"), ("candidate_job_cpu_ms", "candidate_cpu_ms")):
                assert by_arm[arm][mine] == published["by_arm"][arm][old], (arm, mine)
        for deck in paired:
            assert paired[deck]["i137_delta_sum"] == published["decks"][deck]["baseline_paired_delta_sum"]
            assert paired[deck]["candidate_delta_sum"] == published["decks"][deck]["candidate_paired_delta_sum"]
        print("self-test: reproduced published 880-job changes, units, CPU, paired deck sums")
    else:
        (run / "vs-i137.json").write_text(json.dumps(result, indent=2) + "\n")
        print(json.dumps({"changed_win_turns": changed, "by_arm": by_arm}, indent=2))


if __name__ == "__main__":
    main()
