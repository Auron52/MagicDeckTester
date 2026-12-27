#!/usr/bin/env python3
"""Pool the five NC retirement A/B batches (ab1..ab5): per deck, pair games by gi between __base and __ret
(only games finished in BOTH arms), faster/slower/net (unwon = 9), CPU from completed jobs' cpu= column,
digest identity. Duplicate (deck,arm,gi) across batches must agree (determinism check)."""
import re, sys, collections
D = sys.argv[1] if len(sys.argv) > 1 else "/workspaces/MagicDeckTester/build/scratch/nc-retire"
W = collections.defaultdict(dict)      # (deck, arm) -> gi -> wt
conflicts = []
J = {}                                  # (deck, arm) -> (played, avg, digest, cpu, batch)
for b in ["ab1", "ab2", "ab3", "ab4", "ab5"]:
    for l in open("%s/%s.err" % (D, b), errors="replace"):
        m = re.search(r"\[win\] job=(\S+)__(\S+)_s\d+ gi=(\d+) wt=(-?\d+)", l)
        if m:
            wt = int(m.group(4)); wt = wt if wt > 0 else 9
            k = (m.group(1), m.group(2)); gi = int(m.group(3))
            if gi in W[k] and W[k][gi] != wt: conflicts.append((b, k, gi, W[k][gi], wt))
            W[k][gi] = wt
    for l in open("%s/%s.out" % (D, b), errors="replace"):
        m = re.match(r"(\S+)__(\S+)_s(\d+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+) cpu=(\d+)", l)
        if m:
            J[(m.group(1), m.group(2))] = (int(m.group(4)), m.group(5), m.group(6), int(m.group(9)), b, m.group(3))
decks = sorted({k[0] for k in W if k[1] in ("base", "ret")} | {k[0] for k in J if k[1] in ("base", "ret")})
moved = []
print("%-18s %5s %4s %7s %8s %4s %4s %5s %8s %4s %s" % ("deck", "pair", "full", "base", "delta", "fast", "slow", "net", "cpu%", "dig", "note"))
T = [0, 0.0, 0.0, 0, 0, 0, 0]
deckrows = []
for d in decks:
    a = W.get((d, "base"), {}); r = W.get((d, "ret"), {})
    common = sorted(set(a) & set(r))
    if not common: 
        print("%-18s   0 (base %d games, ret %d games: unpaired)" % (d, len(a), len(r))); continue
    jb, jr = J.get((d, "base")), J.get((d, "ret"))
    full = bool(jb and jr)
    sa = sum(a[g] for g in common); sr = sum(r[g] for g in common)
    f = sum(1 for g in common if r[g] < a[g]); s = sum(1 for g in common if r[g] > a[g])
    for g in common:
        if r[g] > a[g]: moved.append((d, g, a[g], r[g]))
    cpu = "" if not full else "%+.2f%%" % (100.0 * (jr[3] - jb[3]) / jb[3])
    dig = "" if not full else ("=" if jb[2] == jr[2] else "MOV")
    note = "" if full else "partial: base %d/ret %d" % (len(a), len(r))
    if full:
        T[5] += jb[3]; T[6] += jr[3]
    T[0] += len(common); T[1] += sa; T[2] += sr; T[3] += f; T[4] += s
    deckrows.append((d, len(common), full, sa / len(common), (sr - sa) / len(common), f, s, sr - sa, cpu, dig, note))
    print("%-18s %5d %4s %7.4f %+8.4f %4d %4d %+5d %8s %4s %s" % (d, len(common), "y" if full else "n", sa / len(common),
          (sr - sa) / len(common), f, s, sr - sa, cpu, dig, note))
print("%-18s %5d %4s %7.4f %+8.4f %4d %4d %+5d %+7.2f%%" % ("ALL", T[0], "", T[1] / T[0], (T[2] - T[1]) / T[0], T[3], T[4],
      int(T[2] - T[1]), 100.0 * (T[6] - T[5]) / T[5]))
print("cpu ret/base over fully paired jobs: %.4f" % (T[6] / T[5]))
print("determinism conflicts across batches:", conflicts if conflicts else "none")
print("slower games (deck gi base ret):")
for m in moved: print("  %s gi=%d %d -> %d" % m)
for k, v in sorted(J.items()):
    if k[1] == "identnc": print("identnc", k[0], v)
