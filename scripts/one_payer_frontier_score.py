#!/usr/bin/env python3
"""Summarize complete-draw, copied-payment payer-study receipts by phase.

Only engine-scored, strict scenario pairs count. A zero with a capped plan
enumeration remains unknown; a positive lethal count is conclusive at any cap.
"""

import argparse
from collections import defaultdict
import gzip
from pathlib import Path


def fields(line):
    return dict(token.split("=", 1) for token in line.split()[1:] if "=" in token)


def verdict(lethal, checked, enumerated, error, thrown):
    if int(error) or int(thrown):
        return None
    if int(lethal):
        return True
    if int(checked) < int(enumerated):
        return None
    return False


def verdict_reason(lethal, checked, enumerated, error, thrown):
    if int(error) or int(thrown):
        return "score_error"
    if not int(lethal) and int(checked) < int(enumerated):
        return "capped_zero"
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("receipts", type=Path, nargs="+")
    args = parser.parse_args()
    cards = defaultdict(dict)
    frontier = {}
    reasons = {}
    for path in args.receipts:
        opener = gzip.open if path.suffix == ".gz" else open
        with opener(path, "rt") as receipt:
            lines = receipt.readlines()
        for line in lines:
            if line.startswith("[l2-frontier]"):
                d = fields(line)
                if d["bp"] == "0":
                    frontier[d["job"], d["gi"], d["phase"]] = d
            elif line.startswith("[l2-scenario-continuation]"):
                d = fields(line)
                key = d["job"], d["gi"], d["phase"]
                cards[key][d["selected"]] = {
                    "weight": int(d["count"]) / int(d["library"]),
                    "N": verdict(d["lethal"], d["checked"], d["enumerated"],
                                 d["error"], d["thrown"]),
                }
                reason = verdict_reason(d["lethal"], d["checked"], d["enumerated"],
                                        d["error"], d["thrown"])
                if reason:
                    reasons[key, d["selected"], "N"] = reason
            elif line.startswith("[l2-scenario-pair]"):
                d = fields(line)
                key = d["job"], d["gi"], d["phase"]
                # Scenario-continuation rows precede their paired rows.
                if d["selected"] not in cards[key]:
                    raise ValueError(f"missing native scenario before pair: {line}")
                if d["strict"] != "1":
                    reasons[key, d["selected"], d["arm"]] = "strict_gate"
                    continue
                if d["same_board"] == "1":
                    # The engine deliberately skips duplicate continuation work.
                    # Its zeroed alt fields are not a losing verdict: the exact
                    # breakpoint board has the native outcome for this draw.
                    cards[key][d["selected"]][d["arm"]] = cards[key][d["selected"]]["N"]
                    native_reason = reasons.get((key, d["selected"], "N"))
                    if native_reason:
                        reasons[key, d["selected"], d["arm"]] = native_reason
                    continue
                cards[key][d["selected"]][d["arm"]] = verdict(
                    d["alt_lethal"], d["alt_checked"], d["alt_enumerated"],
                    d["alt_error"], d["alt_thrown"])
                reason = verdict_reason(d["alt_lethal"], d["alt_checked"],
                                        d["alt_enumerated"], d["alt_error"], d["alt_thrown"])
                if reason:
                    reasons[key, d["selected"], d["arm"]] = reason

    print("job\tgi\tphase\tcards\tweight\tfrontier_returned\tfrontier_offered\tfrontier_overflow\tfrontier_unmodeled"
          "\tarm\tknown_weight\twin_weight\tunknown_weight\tstrict_gate_weight"
          "\tcapped_zero_weight\tscore_error_weight\tmissing_weight\tbest_predraw_complete"
          "\tbest_after_draw_known\tbest_after_draw_unknown")
    for key in sorted(frontier):
        scenarios = cards.get(key, {})
        if not scenarios:
            continue
        total = sum(s["weight"] for s in scenarios.values())
        if total > 1 + 1e-7:
            raise ValueError(f"card-name distribution exceeds library for {key}: {total}")
        f = frontier[key]
        arms = sorted({arm for s in scenarios.values() for arm in s if arm != "weight"}
                      | {arm for phase, _, arm in reasons if phase == key}
                      | {f"ORACLE_{i}" for i in range(int(f["offered"]))})
        scores = {}
        for arm in arms:
            known = sum(s["weight"] for s in scenarios.values() if s.get(arm) is not None)
            win = sum(s["weight"] for s in scenarios.values() if s.get(arm) is True)
            scores[arm] = known, win
        complete = [win for known, win in scores.values()
                    if abs(total - 1) < 1e-7 and abs(known - 1) < 1e-7]
        predraw = max(complete) if complete else None
        draw_known = sum(s["weight"] for s in scenarios.values()
                         if any(value is True for arm, value in s.items() if arm != "weight"))
        draw_unknown = 1 - total + sum(s["weight"] for s in scenarios.values()
                           if not any(value is True for arm, value in s.items() if arm != "weight")
                           and any(value is None for arm in arms for value in [s.get(arm)]))
        for arm in arms:
            known, win = scores[arm]
            reason_weight = {
                reason: sum(s["weight"] for name, s in scenarios.items()
                            if reasons.get((key, name, arm)) == reason)
                for reason in ("strict_gate", "capped_zero", "score_error")
            }
            missing = max(0.0, 1 - known - sum(reason_weight.values()))
            print("\t".join([
                *key, str(len(scenarios)), f"{total:.9f}", f["returned"], f["offered"],
                f["overflow"], f["unmodeled"], arm, f"{known:.9f}", f"{win:.9f}",
                f"{1 - known:.9f}", f"{reason_weight['strict_gate']:.9f}",
                f"{reason_weight['capped_zero']:.9f}",
                f"{reason_weight['score_error']:.9f}", f"{missing:.9f}",
                "NA" if predraw is None else f"{predraw:.9f}",
                f"{draw_known:.9f}", f"{draw_unknown:.9f}",
            ]))


if __name__ == "__main__":
    main()
