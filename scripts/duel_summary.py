#!/usr/bin/env python3
"""Summarise the per-game `[duel]` lines of an `mtg --batch` stderr (docs/design/duel-s1-plan.md 3.7).

usage: python3 scripts/duel_summary.py <batch.err> [<batch.err> ...]

Per job: games, side A's win share (B wins, draws and unresolved games are "not won" for A), B's share, the
unresolved share, the mean deciding round, and A's win share split by A on the play / on the draw.
"""
import re
import sys
from collections import defaultdict

LINE = re.compile(r"^\[duel\] job=(\S+) gi=(\d+) .*?a_play=(\d) parity=(\S+) winner=(\S+) round=(\d+) "
                  r"a_life=(-?\d+) b_life=(-?\d+)")


def main(paths):
    jobs = defaultdict(list)
    for p in paths:
        with open(p, errors="replace") as f:
            for line in f:
                m = LINE.match(line)
                if m:
                    jobs[m.group(1)].append(m.groups())
    if not jobs:
        print("no [duel] lines found")
        return 1
    print(f"{'job':40s} {'n':>4s} {'A win':>6s} {'B win':>6s} {'none':>5s} {'draw':>5s} {'round':>6s} "
          f"{'A play':>7s} {'A draw':>7s}")
    for job, rows in sorted(jobs.items()):
        n = len(rows)
        a = sum(r[4] == "A" for r in rows)
        b = sum(r[4] == "B" for r in rows)
        none = sum(r[4] == "none" for r in rows)
        dr = sum(r[4] == "draw" for r in rows)
        decided = [int(r[5]) for r in rows if r[4] in ("A", "B")]
        rnd = sum(decided) / len(decided) if decided else float("nan")
        play = [r for r in rows if r[2] == "1"]
        draw = [r for r in rows if r[2] == "0"]
        ap = sum(r[4] == "A" for r in play) / len(play) if play else float("nan")
        ad = sum(r[4] == "A" for r in draw) / len(draw) if draw else float("nan")
        print(f"{job:40s} {n:4d} {a / n:6.1%} {b / n:6.1%} {none / n:5.1%} {dr / n:5.1%} {rnd:6.2f} "
              f"{ap:7.1%} {ad:7.1%}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
