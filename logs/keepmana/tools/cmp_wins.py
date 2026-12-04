#!/usr/bin/env python3
"""cmp_wins.py <base_dir> <new_dir> [suffix_new]: per-game win-turn diff of matching .wins files."""
import sys, os, glob
base, new = sys.argv[1], sys.argv[2]
suf = sys.argv[3] if len(sys.argv) > 3 else ""
def load(p):
    d = {}
    for line in open(p):
        f = line.split()
        if len(f) >= 2: d[int(f[0])] = (int(f[1]), f[2] if len(f) > 2 else "")
    return d
U = lambda w: 99 if w < 0 else w
tot_f = tot_s = 0
for bp in sorted(glob.glob(os.path.join(base, "keepmana*.wins"))):
    name = os.path.basename(bp)[:-5]
    np_ = os.path.join(new, name + suf + ".wins")
    if not os.path.exists(np_): continue
    b, n = load(bp), load(np_)
    same = sum(1 for g in b if g in n and b[g][1] == n[g][1])
    faster = [(g, b[g][0], n[g][0]) for g in b if g in n and U(n[g][0]) < U(b[g][0])]
    slower = [(g, b[g][0], n[g][0]) for g in b if g in n and U(n[g][0]) > U(b[g][0])]
    tot_f += len(faster); tot_s += len(slower)
    sb = sum(U(b[g][0]) for g in b if g in n); sn = sum(U(n[g][0]) for g in b if g in n)
    print(f"{name}: games={len(b)} digest-same={same} faster={len(faster)} slower={len(slower)} sum_turns {sb}->{sn}")
    for g, x, y in slower: print(f"   SLOWER gi={g} {x} -> {y}")
print(f"TOTAL faster={tot_f} slower={tot_s}")
