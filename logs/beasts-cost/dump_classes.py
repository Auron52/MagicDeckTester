#!/usr/bin/env python3
"""Per-hand-class cost attribution from MTG_KEEP_BENCH_DUMP tsv files (read-only).

usage: dump_classes.py <dump.tsv> [<dump2.tsv> ...]
Columns: i, wall_ms, cpu_ms, win_turn, units, describe_cell(...).
Prints: overall mean, cost share of the top 1/10%, per-label presence contrast
(mean cpu with the label vs without), a pure-python OLS of cpu ms on label counts,
and a few named classes (mana-Aura hands with no untapped green source, etc.).
"""
import sys, re, collections

def load(path):
    rows = []
    for line in open(path):
        p = line.rstrip("\n").split("\t")
        if len(p) < 6:
            continue
        i, ms, cpu, wt, units, desc = int(p[0]), float(p[1]), float(p[2]), float(p[3]), int(p[4]), p[5]
        side = "play" if " play " in desc else "draw"
        hand = {}
        h = desc.split("hand: ", 1)[1] if "hand: " in desc else ""
        for part in h.split("; "):
            part = part.strip()
            m = re.match(r"(.*) x(\d+)$", part)
            if m:
                hand[m.group(1)] = int(m.group(2))
        rows.append(dict(i=i, ms=ms, cpu=cpu, wt=wt, units=units, side=side, hand=hand, desc=desc))
    return rows

def solve(A, b):
    n = len(A)
    M = [row[:] + [b[k]] for k, row in enumerate(A)]
    for c in range(n):
        p = max(range(c, n), key=lambda r: abs(M[r][c]))
        if abs(M[p][c]) < 1e-12:
            continue
        M[c], M[p] = M[p], M[c]
        for r in range(n):
            if r != c and M[r][c] != 0:
                f = M[r][c] / M[c][c]
                for k in range(c, n + 1):
                    M[r][k] -= f * M[c][k]
    return [M[k][n] / M[k][k] if abs(M[k][k]) > 1e-12 else 0.0 for k in range(n)]

def ols(rows, labels, key):
    X = [[1.0] + [float(r["hand"].get(l, 0)) for l in labels] + [1.0 if r["side"] == "play" else 0.0] for r in rows]
    y = [r[key] for r in rows]
    p = len(X[0])
    XtX = [[sum(x[a] * x[b] for x in X) for b in range(p)] for a in range(p)]
    Xty = [sum(x[a] * yy for x, yy in zip(X, y)) for a in range(p)]
    return solve(XtX, Xty)

def main():
    for path in sys.argv[1:]:
        rows = load(path)
        n = len(rows)
        tot = sum(r["cpu"] for r in rows)
        tu = sum(r["units"] for r in rows)
        print(f"=== {path}: n={n} mean cpu={tot/n:.1f} ms  mean units={tu/n:.0f}  cpu_us/unit={1000*tot/max(tu,1):.2f}")
        srt = sorted(rows, key=lambda r: -r["cpu"])
        for frac in (0.01, 0.10, 0.25, 0.5):
            k = max(1, int(frac * n))
            print(f"  slowest {frac*100:.0f}%: {100*sum(r['cpu'] for r in srt[:k])/tot:.1f}% of cpu")
        wtc = collections.defaultdict(list)
        for r in rows:
            wtc[r["wt"]].append(r["cpu"])
        print("  by win turn: " + "  ".join(f"t{k:g}:n={len(v)} mean={sum(v)/len(v):.0f}ms share={100*sum(v)/tot:.0f}%" for k, v in sorted(wtc.items())))
        for s in ("play", "draw"):
            v = [r["cpu"] for r in rows if r["side"] == s]
            print(f"  {s}: n={len(v)} mean={sum(v)/max(len(v),1):.0f}ms")
        labels = sorted({l for r in rows for l in r["hand"]})
        print("  label                         n_with  mean_with  mean_without  ratio")
        res = []
        for l in labels:
            w = [r["cpu"] for r in rows if r["hand"].get(l, 0) > 0]
            wo = [r["cpu"] for r in rows if r["hand"].get(l, 0) == 0]
            if w and wo:
                res.append((sum(w) / len(w) / (sum(wo) / len(wo)), l, len(w), sum(w) / len(w), sum(wo) / len(wo)))
        for ratio, l, nw, mw, mwo in sorted(res, reverse=True):
            print(f"  {l[:30]:30s} {nw:6d}  {mw:9.0f}  {mwo:12.0f}  {ratio:5.2f}")
        coef = ols(rows, labels, "cpu")
        print(f"  OLS cpu ms = {coef[0]:.0f} + sum(coef x count) + play {coef[-1]:+.0f}")
        for c, l in sorted(zip(coef[1:-1], labels), reverse=True):
            print(f"    {l[:30]:30s} {c:+8.0f} ms/copy")

if __name__ == "__main__":
    main()
