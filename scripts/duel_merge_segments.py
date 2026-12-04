#!/usr/bin/env python3
"""Merge a duel batch that ran in resumed SEGMENTS (an RSS-capped `mtg --batch --resume` loop) into one
batch.err / batch.out that `duel_compare.py report` can read.

  duel_merge_segments.py <outdir> <seg> [<seg> ...]      (segments in run order, e.g. run2 iter1 iter2 iter3 iter4)

Each segment is <outdir>/batch.err.<seg> + <outdir>/batch.out.<seg>. A resumed run re-prints every reused job's
line, but the partial records carry no CPU, so a reused job prints cpu=0: the merged batch.out takes each job's line
from the FIRST segment that played it (cpu != 0 there, ms/units/digest checked equal to the final line). Per-game
stderr lines ([duel], [duel-cost]) are taken from the LAST segment that printed them (a game whose line printed but
whose partial record did not land before a kill was replayed by the next segment; the replay is the one recorded).
The originals are kept as batch.err.final / batch.out.final. Prints a consistency summary (and fails on a mismatch).
"""
import os
import re
import shutil
import sys

JOB_RE = re.compile(r"^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)")
GAME_RE = re.compile(r"^\[(duel|duel-cost)\] job=(\S+) (?:gi=\d+ )?(?:side=([AB]))?")
WIN_RE = re.compile(r"winner=(\S+)")


def main():
    out, segs = sys.argv[1], sys.argv[2:]
    for f in ("batch.err", "batch.out"):
        if not os.path.exists(os.path.join(out, f + ".final")):
            shutil.copy2(os.path.join(out, f), os.path.join(out, f + ".final"))
    final = {}
    tail = []
    for line in open(os.path.join(out, "batch.out.final"), errors="replace"):
        m = JOB_RE.match(line)
        if m:
            final[m.group(1)] = (line, m.groups())
        else:
            tail.append(line)
    first = {}
    for s in segs:
        for line in open(os.path.join(out, "batch.out." + s), errors="replace"):
            m = JOB_RE.match(line)
            if m and m.group(1) not in first and m.group(7) != "0":
                first[m.group(1)] = (line, m.groups())
    bad = 0
    lines = []
    for job, (line, g) in final.items():
        f = first.get(job)
        if f is None:
            lines.append(line)   # a genuine cpu=0 job, or one only the final segment played
            continue
        if f[1][:6] != g[:6]:
            bad += 1
            print("MISMATCH", job, f[1], g)
        lines.append(f[0])
    with open(os.path.join(out, "batch.out"), "w") as fo:
        fo.writelines(lines + tail)
    last = {}
    dup = same = 0
    for s in segs:
        for line in open(os.path.join(out, "batch.err." + s), errors="replace"):
            m = GAME_RE.match(line)
            if not m:
                continue
            key = (m.group(1), m.group(2), m.group(3))
            if key in last:
                dup += 1
                if m.group(1) == "duel":
                    w0, w1 = WIN_RE.search(last[key][1]), WIN_RE.search(line)
                    same += bool(w0 and w1 and w0.group(1) == w1.group(1))
            last[key] = (s, line)
    with open(os.path.join(out, "batch.err"), "w") as fe:
        fe.writelines(v[1] for v in last.values())
    n_duel = sum(1 for k in last if k[0] == "duel")
    n_cpu0 = sum(1 for _, (line, g) in final.items() if g[6] == "0" and job_not_in(first, _))
    print("jobs %d (cpu restored from first segment %d, still cpu=0 %d), duel lines %d, cost lines %d, "
          "re-printed game lines %d (duel re-plays with the same winner: %d), mismatches %d"
          % (len(final), len(first), n_cpu0, n_duel, len(last) - n_duel, dup, same, bad))
    sys.exit(1 if bad else 0)


def job_not_in(d, j):
    return j not in d


if __name__ == "__main__":
    main()
