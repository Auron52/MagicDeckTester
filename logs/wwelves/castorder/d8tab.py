#!/usr/bin/env python3
"""d8tab.py <err>: per game off vs list (and other arms) from [win] lines; prints the games where list is slower."""
import sys, re, collections
r = collections.defaultdict(dict)
for l in open(sys.argv[1], errors="ignore"):
    m = re.search(r"\[win\] job=(\w+)\.(\w+) gi=(\d+) wt=(-?\d+)", l)
    if m: r[(m.group(2), int(m.group(3)))][m.group(1)] = 9 if int(m.group(4)) < 0 else int(m.group(4))
bad = [(k, v) for k, v in sorted(r.items()) if v.get("list", 9) > v.get("off", 9)]
print(len(r), "games;", len(bad), "list slower:")
for k, v in bad: print(" ", k, v)
