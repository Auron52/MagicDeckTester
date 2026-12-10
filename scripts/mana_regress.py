#!/usr/bin/env python3
"""Mana-solver spike: per-record regression between two shadow runs of the SAME games (play is identical, so the
sampled queries line up one to one). Answers: which verdicts did a fix gain, and which previously-correct verdicts did
it break (newly wrong, newly unmodelled, newly false-payable)?

  python3 scripts/mana_regress.py <base.err> <new.err> [--top 15]

Each `[mana-shadow]` record is keyed by (job, gi, seed, T, m, kind, site, steps, occurrence) and classed:
  OK          payable + the engine/oracle pays + the certificate passes (or no plan to replay);
              unpayable + nothing pays it
  GAIN        (site records) payable where the site refuses, certificate passes: a candidate the engine missed
  MISS        unpayable, but the engine or the oracle pays it
  FALSE-PAY   payable, certificate fails a real tap (not shape-only), or payable where nothing pays and no certificate
  CERT-SHAPE  payable, certificate fails on shape only (payment count)
  UNMODELED / CAPPED
"""
import argparse, collections, json, sys

PAYS = ("pays", "pays-order", "pays-new")


def cls(r):
    v = r["v"]
    if v == "unmodeled":
        return "UNMODELED"
    if v == "capped":
        return "CAPPED"
    cert = r.get("cert", "-")
    if r["k"] == "oracle":
        pays = r.get("oracle") in PAYS or r.get("engine") == 1
        if v == "payable":
            if cert not in ("-", "pass"):
                return "CERT-SHAPE" if r.get("cert_shape") == 1 else "FALSE-PAY"
            return "OK" if pays or cert == "pass" else "FALSE-PAY"
        return "MISS" if pays else "OK"
    # site
    if v == "payable":
        if cert not in ("-", "pass"):
            return "CERT-SHAPE" if r.get("cert_shape") == 1 else "FALSE-PAY"
        return "OK" if r.get("agree") == 1 else ("GAIN" if cert == "pass" else "FALSE-PAY")
    return "OK" if r.get("agree") == 1 else "MISS"


def load(path):
    out, seen = {}, collections.Counter()
    for ln in open(path, errors="replace"):
        if not ln.startswith("[mana-shadow] "):
            continue
        try:
            r = json.loads(ln[14:])
        except ValueError:
            continue
        k0 = (r["job"], r["gi"], r["seed"], r["T"], r["m"], r["k"], r["site"], r["steps"])
        seen[k0] += 1
        out[k0 + (seen[k0],)] = r
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("base")
    ap.add_argument("new")
    ap.add_argument("--top", type=int, default=15)
    ap.add_argument("--label", default="")
    ap.add_argument("--breaks", action="store_true", help="also break the broke records down by their new reason")
    a = ap.parse_args()
    b, n = load(a.base), load(a.new)
    keys = set(b) & set(n)
    trans = collections.Counter()
    ex = {}
    brk = collections.Counter()
    brk_ex = {}
    for k in keys:
        cb, cn = cls(b[k]), cls(n[k])
        trans[(k[0], k[5], cb, cn)] += 1
        if cb != cn:
            ex.setdefault((k[0], k[5], cb, cn), (k[2], k[3], k[7][:100], n[k].get("why") or n[k].get("cert_why") or ""))
            if a.breaks and cb in ("OK", "GAIN") and cn not in ("OK", "GAIN"):
                w = (n[k].get("why") or n[k].get("cert_why") or "")[:60]
                bk = (k[0], k[5], cb, cn, w); brk[bk] += 1; brk_ex.setdefault(bk, (k[2], k[3], k[7][:80]))
    print("records: base %d, new %d, matched %d%s" % (len(b), len(n), len(keys),
          "" if len(b) == len(n) == len(keys) else "  (UNALIGNED: play or sampling differs)"))
    jobs = sorted({k[0] for k in keys})
    good = ("OK", "GAIN")
    print("\n| job | kind | records | gained (bad -> OK/GAIN) | broke (OK/GAIN -> bad) | other changes |")
    print("|---|---|---|---|---|---|")
    for j in jobs:
        for kind in ("oracle", "site"):
            rows = {t: c for t, c in trans.items() if t[0] == j and t[1] == kind}
            if not rows:
                continue
            tot = sum(rows.values())
            gained = sum(c for t, c in rows.items() if t[2] not in good and t[3] in good)
            broke = sum(c for t, c in rows.items() if t[2] in good and t[3] not in good)
            other = sum(c for t, c in rows.items() if t[2] != t[3]) - gained - broke
            print("| %s | %s | %d | %d | %d | %d |" % (j, kind, tot, gained, broke, other))
    print("\nTransitions (base -> new), changed only:")
    for t, c in sorted(((t, c) for t, c in trans.items() if t[2] != t[3]), key=lambda x: -x[1])[:a.top * 3]:
        print("  %6d  %-24s %-6s %-10s -> %-10s e.g. seed %s T%s %s | %s" % ((c,) + t + ex[t]))
    if a.breaks:
        print("\nBreaks by new reason:")
        for t, c in brk.most_common(a.top * 2):
            print("  %6d  %s %s %s -> %s | %s | e.g. seed %s T%s %s" % ((c,) + t + brk_ex[t]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
