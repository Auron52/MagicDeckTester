#!/usr/bin/env python3
"""Step 1a: classify hook B's remaining misses (line-keep rescues the backtracker does not reproduce).

    python3 logs/line-payer/classify_b.py <probe.jsonl> [ctx]

A miss is a B event with res exhausted / capped. GapAt (LinePayProbe.cpp) names the first line-keep payment whose
result is NOT among the enumerated payments on its own recorded board (gap_*), or none (no-gap: every line-keep
payment is enumerable, so the miss is the transfer model's, the bound's, the memo's or a cap's).
"""
import collections, json, re, sys

def pool(s):
    d = collections.Counter()
    if s in ("-", None):
        return d
    for c, n in re.findall(r"([WUBRGC*])(\d+)", s):
        d[c] += int(n)
    return d

def strip(t):
    return re.sub(r"#\d+", "", t or "")

def main():
    ctx = sys.argv[2] if len(sys.argv) > 2 else None
    cls = collections.Counter()
    per_deck = collections.defaultdict(collections.Counter)
    sig = collections.Counter()
    ex = {}
    n = 0
    for ln in open(sys.argv[1], errors="replace"):
        try:
            e = json.loads(ln)
        except ValueError:
            continue
        if e.get("ev") != "B" or e.get("res") not in ("exhausted", "capped"):
            continue
        if ctx and e.get("ctx") != ctx:
            continue
        n += 1
        if "gap_at" not in e:
            k = "no-gap (%s)" % e["res"] + (" conflicts" if e.get("conf", 0) else "") + (" unmod-skips" if e.get("unmod_skips", 0) else "")
        else:
            pre, lk, py = pool(e["gap_pre_float"]), pool(e["gap_lrk_float"]), pool(e["gap_payer_float"])
            lt = set(strip(x) for x in e["gap_lrk_taps"].split(",") if x)
            pt = set(strip(x) for x in e["gap_payer_taps"].split(",") if x) if e["gap_payer_taps"] != "FAIL" else None
            if pt is None:
                k = "gap: payer fails the cast alone"
            elif sum(lk.values()) > sum(pre.values()) and len(lt) > len(pt):
                k = "gap: over-tap (more sources, excess floats)"
            elif sum(lk.values()) > sum(py.values()) and lt <= pt | lt and sum(lk.values()) <= sum(pre.values()):
                k = "gap: float left unspent"
            elif sum(lk.values()) > sum(pre.values()):
                k = "gap: output choice (filter / multi-unit source floats excess)"
            elif lk != py and sum(lk.values()) == sum(py.values()):
                k = "gap: float colour choice"
            else:
                k = "gap: other"
            if e.get("gap_trunc"):
                k += " [enum truncated]"
            s = "%s %s | lrk %s -> %s | payer %s -> %s | pre %s" % (e["gap_card"], e["gap_bill"], strip(e["gap_lrk_taps"]), e["gap_lrk_float"],
                                                                 strip(e["gap_payer_taps"]), e["gap_payer_float"], e["gap_pre_float"])
            sig[(e["job"], s)] += 1
        cls[k] += 1
        per_deck[e["job"]][k] += 1
        ex.setdefault(k, e)
    print("misses: %d\n" % n)
    for k, v in cls.most_common():
        print("%6d  %s" % (v, k))
    print("\nper deck:")
    for d in sorted(per_deck):
        print("  %s: %s" % (d, dict(per_deck[d])))
    print("\ntop gap signatures:")
    for (j, s), v in sig.most_common(25):
        print("%5d  %s  %s" % (v, j, s))
    print("\nexamples:")
    for k, e in ex.items():
        print("--", k)
        print("  ", json.dumps({x: e[x] for x in ("job", "ctx", "gi", "seed", "turn", "phase", "res", "line") if x in e})[:1500])
main()
