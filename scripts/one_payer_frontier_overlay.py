#!/usr/bin/env python3
"""Overlay newer complete-run frontier phase scores on a fixed corpus.

The last input containing a phase replaces every arm row for that phase.
Use this only for reruns of the same fixed game seeds and study source.
"""

import argparse
import csv
from collections import defaultdict
from pathlib import Path
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scores", type=Path, nargs="+")
    args = parser.parse_args()
    phases = {}
    header = None
    for path in args.scores:
        with path.open(newline="") as source:
            reader = csv.DictReader(source, delimiter="\t")
            if header is None:
                header = reader.fieldnames
            elif reader.fieldnames != header:
                raise ValueError(f"score columns differ in {path}")
            grouped = defaultdict(list)
            for row in reader:
                key = row["job"], row["gi"], row["phase"]
                grouped[key].append(row)
            for key, rows in grouped.items():
                if key in phases:
                    before = phases[key][0]
                    after = rows[0]
                    if (before["cards"], before["weight"]) != (after["cards"], after["weight"]):
                        raise ValueError(f"draw support differs for {key} in {path}")
                phases[key] = rows
    writer = csv.DictWriter(sys.stdout, fieldnames=header, delimiter="\t", lineterminator="\n")
    writer.writeheader()
    for key in sorted(phases):
        writer.writerows(phases[key])


if __name__ == "__main__":
    main()
