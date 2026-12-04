#!/usr/bin/env python3
"""Compare two duel batch runs line by line (the shared-mulligan identity gate, docs/design/duel-s1-plan.md 7.1).

  duel_ident.py <run_a_dir> <run_b_dir>

Reads each run's batch.err ([duel] lines; the cpu fields a_cpu_ms / b_cpu_ms are dropped, everything else must match)
and batch.out (per-job result lines: played / avg / digest / units must match, ms / cpu dropped). Prints the number of
duels and jobs compared, every difference, and the CPU totals of both runs (the saving). Exit 1 on any difference.
"""
import re
import sys

DUEL = re.compile(r"^\[duel\] job=(\S+) gi=(\d+) (.*)$")
COST = re.compile(r"^\[duel-cost\] job=(\S+) gi=\d+ side=([AB]) setup_cpu_ms=(\d+) .*?mull=(\S+)")
JOB = re.compile(r"^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)")


def read(d):
    duels, cpu, jobs, setup, mull = {}, 0, {}, 0, {}
    for line in open(d + "/batch.err", errors="replace"):
        m = DUEL.match(line)
        if m:
            rest = re.sub(r" a_cpu_ms=\d+ b_cpu_ms=\d+", "", m.group(3)).strip()
            duels[(m.group(1), m.group(2))] = rest
            for x in re.findall(r"[ab]_cpu_ms=(\d+)", m.group(3)):
                cpu += int(x)
            continue
        m = COST.match(line)
        if m:
            setup += int(m.group(3))
            mull[m.group(4)] = mull.get(m.group(4), 0) + 1
    for line in open(d + "/batch.out", errors="replace"):
        m = JOB.match(line)
        if m:
            jobs[m.group(1)] = (m.group(2), m.group(3), m.group(4), m.group(6), int(m.group(7)))
    return duels, cpu, jobs, setup, mull


def main():
    a, b = sys.argv[1], sys.argv[2]
    da, ca, ja, sa, ma = read(a)
    db, cb, jb, sb, mb = read(b)
    bad = 0
    for k in sorted(set(da) | set(db)):
        if da.get(k) != db.get(k):
            bad += 1
            print("DUEL DIFF %s gi=%s\n  a: %s\n  b: %s" % (k[0], k[1], da.get(k), db.get(k)))
    for k in sorted(set(ja) | set(jb)):
        x, y = ja.get(k), jb.get(k)
        if (x and x[:4]) != (y and y[:4]):
            bad += 1
            print("JOB DIFF %s\n  a: %s\n  b: %s" % (k, x, y))
    jca = sum(v[4] for v in ja.values())
    jcb = sum(v[4] for v in jb.values())
    print("compared: %d duels, %d jobs; differences: %d" % (len(set(da) | set(db)), len(set(ja) | set(jb)), bad))
    print("duel side cpu (a_cpu_ms + b_cpu_ms): a %.1f s, b %.1f s (b/a %.3f)" % (ca / 1e3, cb / 1e3, cb / ca if ca else 0))
    print("setup cpu: a %.1f s, b %.1f s; job cpu (all jobs): a %.1f s, b %.1f s (b/a %.3f)"
          % (sa / 1e3, sb / 1e3, jca / 1e3, jcb / 1e3, jcb / jca if jca else 0))
    print("mulligan routes: a %s, b %s" % (ma, mb))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
