#!/usr/bin/env python3
"""Summarise [rss-cap] snapshots in a batch.err: per snapshot, in-flight games by (deck, gi)."""
import collections
import re
import sys

for path in sys.argv[1:]:
    print("==", path)
    snap = None
    snaps = []
    with open(path, errors="replace") as f:
        for line in f:
            if line.startswith("[rss-cap] mtg:"):
                m = re.search(r"rss=([0-9.]+)G", line)
                snap = {"rss": float(m.group(1)), "games": []}
                snaps.append(snap)
                continue
            if snap is not None and line.startswith("[rss-cap]   in flight:"):
                parts = line.split()
                job, gi, el = parts[3], parts[4], parts[5]
                arm, deck = job.split("__")[0], job.split("__")[1]
                snap["games"].append((deck, int(gi[3:]), int(el.rstrip("s")), arm))
                continue
            snap = None if not line.startswith("[rss-cap]") else snap
    for s in snaps:
        c = collections.defaultdict(list)
        for deck, gi, el, arm in s["games"]:
            c[(deck, gi)].append(el)
        print(f"  rss={s['rss']}G  n={len(s['games'])}")
        for k in sorted(c):
            print(f"    {k[0]:14s} gi={k[1]:<3d} n={len(c[k]):2d} elapsed={sorted(c[k])}")
