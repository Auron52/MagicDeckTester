#!/usr/bin/env python3
"""Step-0 probe: per-context breakdown of the per-event JSONL (MTG_LINEPAY_PROBE_OUT).

    python3 logs/line-payer/events.py <events.jsonl> [ctx]

Prints, per context (real / trial / search / oracle): hook-A outcome counts, the top dropped lines per outcome,
and hook-B outcomes. The JSONL is capped at 4000 lines per job@ctx, so the search counts here are a sample; the
exact totals are the [linepay] exit lines (summarize.py).
"""
import collections
import json
import sys


def main():
    path = sys.argv[1]
    only = sys.argv[2] if len(sys.argv) > 2 else None
    ev = [json.loads(l) for l in open(path, errors="replace") if l.startswith("{")]
    by = collections.defaultdict(list)
    for e in ev:
        by[e.get("ctx", "?")].append(e)
    for ctx in sorted(by):
        if only and ctx != only:
            continue
        es = by[ctx]
        a = [e for e in es if e["ev"] == "A"]
        b = [e for e in es if e["ev"] == "B"]
        print("== ctx=%s: %d A events, %d B events" % (ctx, len(a), len(b)))
        res = collections.Counter(e["res"] for e in a)
        print("  A outcomes:", dict(res.most_common()))
        print("  A prefix_inf:", sum(1 for e in a if e.get("prefix_inf")),
              " enum_trunc:", sum(1 for e in a if e.get("enum_trunc")),
              " float_line:", sum(1 for e in a if e.get("float_line")),
              " after_drop:", sum(1 for e in a if e.get("after_drop")))
        for r in ("exhausted", "realised", "capped", "unmodeled", "root-infeasible", "single"):
            c = collections.Counter()
            for e in a:
                if e["res"] != r:
                    continue
                tag = " [prefix_inf]" if e.get("prefix_inf") else ""
                c[(e["job"], " > ".join(x["card"] + x["bill"] for x in e["line"]) + tag)] += 1
            if c:
                print("  -- %s (top):" % r)
                for (job, k), v in c.most_common(8):
                    print("     %4d %s: %s" % (v, job, k))
        resb = collections.Counter(e["res"] for e in b)
        print("  B outcomes:", dict(resb.most_common()), " same_end:", sum(1 for e in b if e.get("same_end")))
        um = collections.Counter(e.get("unmod_why", "") for e in es if e["res"] == "unmodeled")
        if um:
            print("  unmodeled why:", dict(um.most_common(8)))


main()
