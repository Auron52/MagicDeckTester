#!/usr/bin/env python3
"""tdiff.py <a.json> <b.json> [maxturn]: per-turn actions of two --log-dir traces, side by side (compact)."""
import json, sys
def acts(p):
    j = json.load(open(p)); out = {}
    for t in j["turns"]:
        k = (t["turn"], t["phase"])
        s = []
        for a in t["actions"]:
            ty = a.get("type", ""); nm = a.get("cardName", "")
            if ty in ("PLAY_LAND",): s.append("L:" + nm)
            elif ty == "CAST_SPELL": s.append(nm + (f"(X={a['x']})" if "x" in a else "") + (f"[k{a['kicks']}]" if "kicks" in a else ""))
            elif ty in ("ATTACK", "DECLARE_ATTACKERS"): s.append("ATK")
            else: s.append(ty[:6] + ":" + nm[:14])
        out.setdefault(k, []).extend(s)
    return out, j.get("result")
A, ra = acts(sys.argv[1]); B, rb = acts(sys.argv[2]); mt = int(sys.argv[3]) if len(sys.argv) > 3 else 9
for k in sorted(set(A) | set(B), key=lambda k: (k[0], k[1])):
    if k[0] > mt: continue
    a = A.get(k, []); b = B.get(k, [])
    print(f"T{k[0]} {k[1][:6]} {'==' if a == b else '!='}\n  A: {' | '.join(a)}\n  B: {' | '.join(b)}" if a != b else f"T{k[0]} {k[1][:6]} == {' | '.join(a)[:150]}")
print("A", ra, "\nB", rb)
