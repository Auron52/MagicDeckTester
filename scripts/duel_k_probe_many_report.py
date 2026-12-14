#!/usr/bin/env python3
"""Strict result check and per-deck/per-choice-kind report for the broader K probe."""

import argparse
import collections
import csv
import hashlib
import json
import re
from pathlib import Path


PROBE = re.compile(r"^\[nc-k-probe\] seed=(\d+) T(\d+) K=(\d+) sample_key=(\d+) choice=\{(.*)\}$")
KS = (4, 8, 16, 32)


def digest(path: Path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def kind(choice):
    if choice == "<pass>":
        return "pass"
    actions = [int(x) for x in re.findall(r" \+ (\d+):", choice)]
    if not actions:
        return "land" if choice.startswith("land=") else "none"
    if all(x == 4 for x in actions):
        return "land"
    if all(x in (0, 1, 4) for x in actions) and any(x in (0, 1) for x in actions):
        return "spell"
    if all(x not in (0, 1, 4) for x in actions):
        return "other"
    return "mixed"


def arm(output: Path, row, k, binary_hash, cards_hash):
    dest = output / row["id"] / f"K{k}"
    marker = dest / "PROBED"
    if not marker.is_file():
        raise ValueError(f"missing marker: {marker}")
    lines = marker.read_text().splitlines()
    if not lines or f'id={row["id"]}' not in lines or f'source={row["source"]}' not in lines \
            or f'job=Q{k}__{row["id"]}' not in lines or f'binary_sha256={binary_hash}' not in lines \
            or f'cards_sha256={cards_hash}' not in lines:
        raise ValueError(f"stale marker: {marker}")
    m = PROBE.fullmatch(lines[0])
    if m is None or tuple(int(m[i]) for i in (1, 2, 3)) != (row["seed"], row["turn"], k):
        raise ValueError(f"invalid marker: {marker}")
    logs = [line for line in (dest / "stderr.log").read_text(errors="replace").splitlines()
            if PROBE.fullmatch(line)]
    if not logs or logs[0] != lines[0]:
        raise ValueError(f"marker is not the first recorded choice: {marker}")
    return m[4], m[5]


def summarize(label, rows):
    n = len(rows)
    print(f"{label:22} n={n:3}  K4!=32 {sum(r['k4'] != r['k32'] for r in rows):3}  "
          f"K8!=32 {sum(r['k8'] != r['k32'] for r in rows):3}  "
          f"K16!=32 {sum(r['k16'] != r['k32'] for r in rows):3}  "
          f"K4!=8 {sum(r['k4'] != r['k8'] for r in rows):3}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--plan", type=Path, required=True)
    ap.add_argument("--output", type=Path, required=True)
    ap.add_argument("--csv", type=Path, required=True)
    ap.add_argument("--binary", type=Path, required=True)
    ap.add_argument("--cards", type=Path, required=True)
    args = ap.parse_args()
    plan = json.loads(args.plan.read_text())
    if not plan["complete_k4"]:
        raise ValueError("plan was selected from incomplete K4 results")
    expected = len(plan["rows"])
    if expected != 4 * len({r["deck"] for r in plan["rows"]}):
        raise ValueError("plan does not have four states per deck")
    binary_hash, cards_hash = digest(args.binary), digest(args.cards)
    rows = []
    for source in plan["rows"]:
        found = {k: arm(args.output, source, k, binary_hash, cards_hash) for k in KS}
        keys = {x[0] for x in found.values()}
        if len(keys) != 1:
            raise ValueError(f'{source["id"]}: different starting states: {found}')
        rows.append({"id": source["id"], "deck": source["deck"], "turn": source["turn"],
                     "source": source["source"], "source_winner": source["source_winner"],
                     "kind": kind(found[32][1]), "sample_key": next(iter(keys)),
                     **{f"k{k}": found[k][1] for k in KS}})
    args.csv.parent.mkdir(parents=True, exist_ok=True)
    with args.csv.open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    summarize("ALL", rows)
    print("by opponent deck:")
    by_deck = collections.defaultdict(list)
    by_kind = collections.defaultdict(list)
    for row in rows:
        by_deck[row["deck"]].append(row)
        by_kind[row["kind"]].append(row)
    for label, part in sorted(by_deck.items()):
        summarize(label, part)
    print("by K32 choice kind:")
    for label, part in sorted(by_kind.items()):
        summarize(label, part)
    print(f"complete: {len(rows)}/{expected} matched states; details: {args.csv}")


if __name__ == "__main__":
    main()
