#!/usr/bin/env python3
"""Choose independent real duel states for the K4/8/16/32 convergence probe.

The small pilot in build/scratch/duel/kprobe/make_probe.py uses one T3 state per deck.
This plan adds five different K4-completed games per deck, at local turns 1 through 5.
The turn-one state covers an early main-phase choice; turns 2-5 retain later decisions.
Every arm will play K4 before its target turn and keep the opponent at K4.
By default the entire K4 A/B arm must be present, so completion order cannot bias
the sample toward the decks that happened to finish first.
"""

import argparse
import copy
import hashlib
import json
import re
from pathlib import Path


def duel_rows(ab: Path):
    rows = {}
    for path in sorted(ab.glob("batch.err.iter*")):
        for line in path.read_text(errors="replace").splitlines():
            if not line.startswith("[duel] job=K4__"):
                continue
            kv = dict(re.findall(r"(\w+)=(\S+)", line))
            name = kv.get("job")
            if name is None or not all(k in kv for k in ("round", "winner", "a_digest", "b_digest")):
                raise ValueError(f"malformed K4 [duel] row in {path}: {line[:180]}")
            relevant = tuple(kv[k] for k in ("round", "winner", "a_digest", "b_digest"))
            if name in rows and rows[name][0] != relevant:
                raise ValueError(f"conflicting K4 [duel] rows: {name}")
            rows[name] = relevant, kv
    return {name: kv for name, (_, kv) in rows.items()}


def choose(jobs, rows, ab: Path, turns, excluded):
    by_deck = {}
    for job in jobs:
        name = job["name"]
        deck = name.split("__", 2)[1]
        if name in excluded or name not in rows or not (ab / (name + ".wins")).is_file():
            continue
        if not (ab / (name + ".wins")).stat().st_size:
            raise ValueError(f"empty K4 .wins: {name}")
        if job["duel"]["a_nc_k"] != 4 or job["duel"]["b_nc_k"] != 4:
            raise ValueError(f"K4 source has non-K4 config: {name}")
        by_deck.setdefault(deck, []).append(job)
    out = []
    for deck, candidates in sorted(by_deck.items()):
        used = set()
        for turn in turns:
            eligible = [j for j in candidates if j["name"] not in used
                        and int(rows[j["name"]]["round"]) >= turn + 1]
            if not eligible:
                raise ValueError(f"{deck}: no distinct K4 game reaching local turn {turn}")
            eligible.sort(key=lambda j: hashlib.sha256(f'{turn}:{j["name"]}'.encode()).digest())
            job = eligible[0]
            name = job["name"]
            used.add(name)
            row = rows[name]
            out.append({"id": f'{deck}__t{turn}__{name.removeprefix("K4__")}',
                        "deck": deck, "turn": turn, "seed": job["seed"],
                        "source": name, "source_round": int(row["round"]),
                        "source_winner": row["winner"], "base_job": copy.deepcopy(job)})
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scratch", type=Path, required=True,
                    help="path to build/scratch/duel in the persistent build volume")
    ap.add_argument("--output", type=Path, required=True)
    ap.add_argument("--allow-partial", action="store_true", help="diagnose selection before the K4 arm finishes")
    args = ap.parse_args()
    ab = args.scratch / "nckK/ab"
    jobs = [j for j in json.loads((ab / "manifest2.json").read_text())["jobs"]
            if j["name"].startswith("K4__")]
    names = [j["name"] for j in jobs]
    if len(names) != len(set(names)) or len(names) != 1199:
        raise ValueError(f"expected 1199 distinct K4 jobs, got {len(names)}")
    rows = duel_rows(ab)
    expected = set(names)
    if set(rows) - expected:
        raise ValueError(f"unexpected K4 [duel] jobs: {sorted(set(rows) - expected)[:5]}")
    done = {n for n in names if (ab / (n + ".wins")).is_file()}
    if not args.allow_partial and (done != expected or set(rows) != expected):
        raise ValueError(f"K4 incomplete: wins={len(done)}/1199 duel_rows={len(rows)}/1199")
    if not args.allow_partial:
        empty = [n for n in names if not (ab / (n + ".wins")).stat().st_size]
        if empty:
            raise ValueError(f"empty K4 .wins: {empty[:5]}")
    # The one-state-per-deck pilot was chosen from early completions. Keep this later sample independent of it.
    excluded = set()
    for path in sorted((args.scratch / "kprobe/manifests").glob("*.json")):
        for job in json.loads(path.read_text())["jobs"]:
            name = job["name"]
            if name.startswith("P4__"):
                excluded.add("K4__" + name.removeprefix("P4__"))
    turns = (1, 2, 3, 4, 5)
    selected = choose(jobs, rows, ab, turns, excluded)
    decks = {j["name"].split("__", 2)[1] for j in jobs}
    chosen_decks = {r["deck"] for r in selected}
    if not args.allow_partial and (chosen_decks != decks or len(selected) != len(turns) * len(decks)):
        raise ValueError(f"missing selected decks: {sorted(decks - chosen_decks)}")
    plan = {"source_manifest": str(ab / "manifest2.json"), "source_k4_jobs": len(jobs),
            "complete_k4": done == expected and set(rows) == expected,
            "excluded_pilot_jobs": sorted(excluded),
            "turns": list(turns), "rows": selected}
    if args.output.exists() and json.loads(args.output.read_text()) != plan:
        raise ValueError(f"refusing to replace an existing different plan: {args.output}")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(plan, indent=2) + "\n")
    print(f'planned {len(selected)} independent states across {len(chosen_decks)}/{len(decks)} decks; '
          f'K4 wins={len(done)}/1199 rows={len(rows)}/1199; complete={plan["complete_k4"]}')


if __name__ == "__main__":
    main()
