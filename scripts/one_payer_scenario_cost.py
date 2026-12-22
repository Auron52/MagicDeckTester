#!/usr/bin/env python3
"""Compare exact scenario work with A0 and priced solves on complete payer phases.

Receipts are overlaid in order: a later targeted rerun replaces all timing rows
for the same job/game/phase. EXACT includes native and offered oracle
continuation scoring, excluding frontier enumeration and copied-prefix replay.
A0 and PRICED use their observed first-bill solve times on those same phases.
"""

import argparse
import csv
import gzip
import math
from collections import defaultdict
from pathlib import Path
from statistics import median


def fields(line):
    return dict(token.split("=", 1) for token in line.split()[1:] if "=" in token)


def complete(rows):
    first = next(iter(rows.values()))
    offered = int(first["frontier_offered"])
    oracle = [row for arm, row in rows.items() if arm.startswith("ORACLE_")]
    return (offered > 0 and first["frontier_overflow"] == "0"
            and first["frontier_unmodeled"] == "0"
            and float(first["weight"]) > 1 - 1e-7
            and len(oracle) == offered
            and all(float(row["known_weight"]) > 1 - 1e-7 for row in oracle))


def receipt_times(path):
    times = defaultdict(lambda: {"EXACT": 0})
    opener = gzip.open if path.suffix == ".gz" else open
    with opener(path, "rt") as source:
        for line in source:
            native = line.startswith("[l2-scenario-continuation]")
            pair = line.startswith("[l2-scenario-pair]")
            a0 = line.startswith("[l2-a0-bill]")
            priced = line.startswith("[l2-priced-bill]")
            if not native and not pair and not a0 and not priced:
                continue
            row = fields(line)
            key = row["job"], row["gi"], row["phase"]
            if native:
                times[key]["EXACT"] += int(row["us"])
            elif pair and row["arm"].startswith("ORACLE_"):
                times[key]["EXACT"] += int(row["alt_us"])
            elif a0 and row["bp"] == "0":
                times[key]["A0"] = int(row["us"])
            elif priced and row["bp"] == "0":
                times[key]["PRICED"] = int(row["us"])
    return times


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scores", type=Path)
    parser.add_argument("receipts", type=Path, nargs="+")
    args = parser.parse_args()

    phases = defaultdict(dict)
    with args.scores.open(newline="") as source:
        for row in csv.DictReader(source, delimiter="\t"):
            phases[row["job"], row["gi"], row["phase"]][row["arm"]] = row

    times = {}
    for path in args.receipts:
        times.update(receipt_times(path))

    by_deck = defaultdict(lambda: defaultdict(list))
    for key, rows in phases.items():
        if not complete(rows):
            continue
        if key not in times:
            raise ValueError(f"missing timing receipt for complete phase {key}")
        for arm in ("EXACT", "A0", "PRICED"):
            if arm not in times[key]:
                raise ValueError(f"missing {arm} time for complete phase {key}")
            by_deck[key[0].split("_")[0]][arm].append(times[key][arm])

    print("deck\tarm\tcomplete\tmedian_us\tp95_us\tmax_us\tsum_us")
    for deck in [*sorted(by_deck), "TOTAL"]:
        for arm in ("EXACT", "A0", "PRICED"):
            values = sorted(by_deck[deck][arm] if deck != "TOTAL"
                            else [value for group in by_deck.values() for value in group[arm]])
            p95 = values[math.ceil(0.95 * len(values)) - 1]
            print(f"{deck}\t{arm}\t{len(values)}\t{median(values):.1f}"
                  f"\t{p95}\t{values[-1]}\t{sum(values)}")


if __name__ == "__main__":
    main()
