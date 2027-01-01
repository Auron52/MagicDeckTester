#!/usr/bin/env python3
"""List the duel's [budget-bind] records (duel-prunes item 5; MTG_DUEL_BIND_LOG, default on) per job, side and turn.

A record is printed by a duel decision root (TurnSolver BindLogScope) when a finite budget actually bound inside it:
binds = budget tests that came back binding; exh = the unit budget was spent; ovr = the mid-pass overrun ceiling was
reached; wx / px = the per-decision work / priced ceiling tripped; pool = candidate pools the budget cut (the block
search). fc=1 marks a decision inside a development forecast game; fc=0 the side's own search (its worlds included).

A second record shape comes from the duel-speed priced pools (DuelSpeed.h BudgetBindLine, printed when an ARMED pool
binds; the pools are default off): `side= turn= what= job= cap_ms= spent_ms=` (no fc/root). Those are listed in their
own table per job, side, turn and `what` (vote_search, vote_w0, vote_declined_round, window leaf, ...).

usage: budget_bind.py <batch.err> [<batch.err> ...] [--own] [--top N]
  --own    only the sides' own searches (fc=0)
  --top N  also list the N records with the most binds
"""
import re
import sys
from collections import defaultdict

REC = re.compile(r"\[budget-bind\] (.*)$")


def parse(line):
    m = REC.search(line)
    if not m:
        return None
    d = {}
    for tok in m.group(1).split():
        if "=" in tok:
            k, v = tok.split("=", 1)
            d[k] = v
    return d


def main(argv):
    own = "--own" in argv
    top = 0
    if "--top" in argv:
        top = int(argv[argv.index("--top") + 1])
    files = [a for i, a in enumerate(argv) if not a.startswith("--") and (i == 0 or argv[i - 1] != "--top")]
    if not files:
        print(__doc__)
        return 2
    agg = defaultdict(lambda: [0, 0, 0, 0, 0, 0])   # (job, side, fc, turn) -> records, binds, exh, ovr, wx|px, pool
    recs = []
    pools = defaultdict(lambda: [0, 0, 0])   # (job, side, turn, what) -> records, cap_ms, spent_ms
    for f in files:
        for line in open(f, errors="replace"):
            d = parse(line)
            if d is None:
                continue
            if "what" in d and "fc" not in d:   # duel-speed pool record (DuelSpeed.h): the side's own search
                p = pools[(d.get("job", "-"), d.get("side", "-"), int(d.get("turn", "0")), d.get("what", "-"))]
                p[0] += 1
                p[1] += int(d.get("cap_ms", "0"))
                p[2] += int(d.get("spent_ms", "0"))
                continue
            if own and d.get("fc") != "0":
                continue
            k = (d.get("job", "-"), d.get("side", "-"), d.get("fc", "?"), int(d.get("turn", "0")))
            a = agg[k]
            a[0] += 1
            a[1] += int(d.get("binds", "0"))
            a[2] += int(d.get("exh", "0"))
            a[3] += int(d.get("ovr", "0"))
            a[4] += 1 if (d.get("wx") == "1" or d.get("px") == "1") else 0
            a[5] += int(d.get("pool", "0"))
            recs.append(d)
    print("%-40s %-4s %-3s %-4s %8s %10s %8s %8s %8s %8s" % ("job", "side", "fc", "turn", "records", "binds", "exh",
                                                              "ovr", "ceil", "pool"))
    for k in sorted(agg):
        a = agg[k]
        print("%-40s %-4s %-3s %-4d %8d %10d %8d %8d %8d %8d" % (k[0][:40], k[1], k[2], k[3], *a))
    if pools:
        print("\nduel-speed priced-pool binds (DuelSpeed.h):")
        print("%-40s %-4s %-4s %-22s %8s %10s %10s" % ("job", "side", "turn", "what", "records", "cap_ms", "spent_ms"))
        for k in sorted(pools):
            p = pools[k]
            print("%-40s %-4s %-4d %-22s %8d %10d %10d" % (k[0][:40], k[1], k[2], k[3][:22], *p))
    if top:
        print("\ntop %d records by binds:" % top)
        recs.sort(key=lambda d: -(int(d.get("binds", 0)) + int(d.get("pool", 0))))
        for d in recs[:top]:
            print(" ".join("%s=%s" % kv for kv in d.items()))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
