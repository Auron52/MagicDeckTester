#!/usr/bin/env python3
"""topdec.py <file.err> [n]: the n heaviest decisions by oracle ms (DECISION-COST lines), and the totals."""
import re, sys
DC = re.compile(r'\[mana-oracle\] DECISION-COST seed=(\d+) job=(\S+) gi=\d+ (T\d+ m\d) plans=(\d+) gate_checked=(\d+) applies=(\d+).*?priced_ms=(\d+) ms=(\d+)(.*)$')
rows = []
for l in open(sys.argv[1], errors='replace'):
    m = DC.match(l)
    if m:
        rows.append((int(m.group(8)), int(m.group(7)), m.group(2), m.group(3), int(m.group(4)), int(m.group(6)),
                     'CAP' if 'BUDGET-SPENT' in m.group(9) else '', m.group(9)[:400]))
rows.sort(reverse=True)
n = int(sys.argv[2]) if len(sys.argv) > 2 else 15
print('decisions=%d oracle_ms=%d priced_ms=%d capped=%d' % (len(rows), sum(r[0] for r in rows), sum(r[1] for r in rows),
                                                              sum(1 for r in rows if r[6])))
for r in rows[:n]:
    print('%8d ms %8d priced  %s %s plans=%d applies=%d %s | %s' % (r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7]))
