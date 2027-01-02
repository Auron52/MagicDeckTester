#!/usr/bin/env python3
"""Aggregate the read-side fidelity audit's [fc-fid] lines (MTG_DUEL_FC_FID=1; src/duel/FcFidelity.h).
Usage: fid_summary.py <batch.err> [...]   Prints counts per class and the worst LOSS lines (largest fc_dmg - rule_dmg),
each with the nearest preceding job/round context line, so a LOSS can be replayed."""
import re
import sys
from collections import Counter

FID = re.compile(r"\[fc-fid\] k=(-?\d+) main=(\d) cls=(\S+) .*? fc_dmg=(-?\d+) rule_dmg=(-?\d+) la_dmg=(-?\d+) wave=(\d+) life=(-?\d+)")
CTX = re.compile(r"job=(\S+) gi=(\d+) round=(\d+)")


def main(paths):
    cls = Counter()
    losses = []
    for p in paths:
        ctx = "?"
        for line in open(p, errors="replace"):
            c = CTX.search(line)
            if c and "[fc-fid]" not in line:
                ctx = f"{c.group(1)} gi={c.group(2)} round={c.group(3)}"
            m = FID.search(line)
            if not m:
                continue
            cls[m.group(3)] += 1
            if m.group(3).startswith("LOSS"):
                losses.append((int(m.group(4)) - int(m.group(5)), int(m.group(4)) >= int(m.group(8)) > int(m.group(5)),
                               ctx, line.strip()))
    total = sum(cls.values())
    print(f"[fc-fid] readings={total} " + " ".join(f"{k}={v}" for k, v in sorted(cls.items())))
    comparable = cls["same"] + cls["LOSS"] + cls["GAIN"]
    if comparable:
        print(f"comparable={comparable} loss_rate={cls['LOSS'] / comparable:.3f} gain_rate={cls['GAIN'] / comparable:.3f}")
    losses.sort(key=lambda x: (not x[1], -x[0]))
    print("worst losses (lethal-hiding first: fc_dmg >= our life > rule_dmg):")
    for gap, lethal, ctx, line in losses[:30]:
        print(f"  gap={gap:3d} lethal_hidden={int(lethal)} {ctx} :: {line}")


if __name__ == "__main__":
    main(sys.argv[1:])
