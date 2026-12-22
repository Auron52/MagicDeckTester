#!/usr/bin/env python3
"""Summarize a fixed-corpus payer frontier score table by deck."""

import argparse
import csv
from collections import Counter, defaultdict
from pathlib import Path


def complete(rows, first):
    offered = int(first["frontier_offered"])
    oracle = [row for arm, row in rows.items() if arm.startswith("ORACLE_")]
    return (offered > 0 and first["frontier_overflow"] == "0"
            and first["frontier_unmodeled"] == "0"
            and float(first["weight"]) > 1 - 1e-7
            and len(oracle) == offered
            and all(float(row["known_weight"]) > 1 - 1e-7 for row in oracle))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scores", type=Path)
    args = parser.parse_args()
    phases = defaultdict(dict)
    with args.scores.open(newline="") as source:
        for row in csv.DictReader(source, delimiter="\t"):
            key = row["job"], row["gi"], row["phase"]
            phases[key][row["arm"]] = row

    summary = defaultdict(Counter)
    for key, rows in phases.items():
        deck = key[0].split("_")[0]
        out = summary[deck]
        first = next(iter(rows.values()))
        out["scored"] += 1
        if int(first["frontier_offered"]) == 0:
            continue
        out["alternatives"] += 1
        if first["frontier_overflow"] == "1":
            out["overflow"] += 1
        elif first["frontier_unmodeled"] == "1":
            out["model_unknown"] += 1
        elif float(first["weight"]) < 1 - 1e-7:
            out["scenario_missing"] += 1
        elif not complete(rows, first):
            oracle = [r for a, r in rows.items() if a.startswith("ORACLE_")]
            if any(float(r["strict_gate_weight"]) > 0 for r in oracle):
                out["strict_gate"] += 1
            elif any(float(r["capped_zero_weight"]) > 0 for r in oracle):
                out["capped_zero"] += 1
            else:
                out["other_unknown"] += 1
        else:
            out["complete"] += 1
            predraw = first["best_predraw_complete"]
            if predraw != "NA" and float(first["best_after_draw_known"]) > float(predraw) + 1e-7:
                out["draw_aware_gap"] += 1
            if all(arm in rows and float(rows[arm]["known_weight"]) > 1 - 1e-7
                   for arm in ("N", "A0", "PRICED_BILL")):
                out["common"] += 1
                native = float(rows["N"]["win_weight"])
                a0 = float(rows["A0"]["win_weight"])
                priced = float(rows["PRICED_BILL"]["win_weight"])
                out["native_win_sum"] += native
                out["a0_win_sum"] += a0
                out["priced_win_sum"] += priced
                for name, value in (("a0", a0), ("priced", priced)):
                    if value > native + 1e-7:
                        out[name + "_better"] += 1
                    elif value < native - 1e-7:
                        out[name + "_worse"] += 1
                    else:
                        out[name + "_tie"] += 1

    columns = ("scored", "alternatives", "complete", "overflow", "strict_gate",
               "capped_zero", "scenario_missing", "model_unknown", "other_unknown",
               "draw_aware_gap", "common", "native_win_sum", "a0_win_sum",
               "priced_win_sum", "a0_better", "a0_tie", "a0_worse",
               "priced_better", "priced_tie", "priced_worse")
    print("deck\t" + "\t".join(columns))
    for deck in [*sorted(summary), "TOTAL"]:
        counts = summary[deck] if deck != "TOTAL" else sum(summary.values(), Counter())
        values = [f"{counts[col]:.9f}" if col.endswith("_sum") else str(counts[col])
                  for col in columns]
        print(deck + "\t" + "\t".join(values))


if __name__ == "__main__":
    main()
