#!/usr/bin/env python3
"""Score read-only one-pip or residual-capacity dominance over L2 receipts."""

import argparse
import csv
import gzip
import re
from collections import Counter, defaultdict
from pathlib import Path


def receipt_lines(path):
    opener = gzip.open if path.suffix == ".gz" else open
    with opener(path, "rt") as source:
        yield from source


def coordinates(spectrum, capacity):
    coordinates = re.findall(r"[WUBRGC]([0-9?]+)", spectrum)
    if len(coordinates) != 6 or any("?" in value for value in coordinates):
        return None
    return tuple(int(value) if capacity else int(value) > 0 for value in coordinates)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("receipt", type=Path)
    parser.add_argument("scores", type=Path)
    parser.add_argument("--capacity", action="store_true",
                        help="use six-pip residual capacity instead of one-pip support")
    parser.add_argument("--source-preserve", action="store_true",
                        help="on equal capacity, retain native if pricing taps a strict superset of sources")
    args = parser.parse_args()
    if args.source_preserve and not args.capacity:
        parser.error("--source-preserve requires --capacity")

    vectors = {}
    for line in receipt_lines(args.receipt):
        if args.capacity:
            accepted = line.startswith("[l2-residual-capacity]") or line.startswith("[l2-residual-spectrum]")
        else:
            accepted = line.startswith("[l2-one-pip-support]") or line.startswith("[l2-residual-spectrum]")
        if not accepted:
            continue
        fields = dict(re.findall(r"(\w+)=([^\s]+)", line))
        if fields["bp"] != "0":
            continue
        key = fields["job"], fields["gi"], fields["phase"]
        def tapped(field):
            raw = fields.get(field)
            return None if raw is None else frozenset() if raw == "-" else frozenset(raw.split(","))

        vectors[key] = (coordinates(fields["native"], args.capacity),
                        coordinates(fields["priced"], args.capacity),
                        tapped("native_tapped"), tapped("priced_tapped"))

    scores = defaultdict(dict)
    with args.scores.open(newline="") as source:
        for row in csv.DictReader(source, delimiter="\t"):
            scores[row["job"], row["gi"], row["phase"]][row["arm"]] = row

    counts = Counter()
    sums = Counter()
    for key, (native, priced, native_tapped, priced_tapped) in vectors.items():
        counts["first_vectors"] += 1
        if native is None or priced is None:
            counts["unknown_vectors"] += 1
            continue
        guard = "N" if all(a >= b for a, b in zip(native, priced)) and native != priced \
            else "PRICED_BILL"
        source_choice = args.source_preserve and native == priced and native_tapped is not None \
            and priced_tapped is not None and native_tapped < priced_tapped
        if source_choice:
            guard = "N"
            counts["source_preserve"] += 1
        counts[f"guard_{guard}"] += 1
        arms = scores[key]
        required = "N", "PRICED_BILL", "PRICED_SEGMENT"
        if any(arm not in arms for arm in required):
            continue
        if any(float(arms[arm]["known_weight"]) < 0.999999
               or int(arms[arm]["frontier_overflow"])
               or int(arms[arm]["frontier_unmodeled"])
               for arm in required):
            continue
        counts["scored_phases"] += 1
        counts[f"scored_guard_{guard}"] += 1
        if source_choice:
            counts["scored_source_preserve"] += 1
        for arm in ("N", "PRICED_BILL"):
            sums[arm] += float(arms[arm]["win_weight"])
        sums["GUARD"] += float(arms[guard]["win_weight"])
        difference = float(arms["PRICED_BILL"]["win_weight"]) - float(arms["N"]["win_weight"])
        if abs(difference) > 0.000001:
            print("directional", *key, "guard=" + guard,
                  "priced_minus_native=" + f"{difference:.9f}")

    for name in sorted(counts):
        print(name, counts[name])
    for name in ("N", "PRICED_BILL", "GUARD"):
        print("win_sum", name, f"{sums[name]:.9f}")


if __name__ == "__main__":
    main()
