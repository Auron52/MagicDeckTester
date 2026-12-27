#!/usr/bin/env python3
"""Compare two mana-oracle censuses on the same corpus (flags.jsonl): per deck x class counts, flags closed / opened by
decision key (seed, gi, turn, phase, plan, cls). usage: census_cmp.py BASE.jsonl NEW.jsonl [deck,...]"""
import json, sys, collections
def load(p, decks):
    out = []
    for l in open(p):
        d = json.loads(l)
        if decks and d["deck"] not in decks: continue
        out.append(d)
    return out
decks = set(sys.argv[3].split(",")) if len(sys.argv) > 3 else None
b = load(sys.argv[1], decks); n = load(sys.argv[2], decks)
if decks is None: decks = set(d["deck"] for d in n)
b = [d for d in b if d["deck"] in decks]
cb = collections.Counter((d["deck"], d["cls"]) for d in b); cn = collections.Counter((d["deck"], d["cls"]) for d in n)
classes = sorted(set(c for _, c in cb) | set(c for _, c in cn))
print("class totals (base -> new):")
for c in classes:
    x = sum(v for (dk, cl), v in cb.items() if cl == c); y = sum(v for (dk, cl), v in cn.items() if cl == c)
    print("  %-22s %7d -> %7d" % (c, x, y))
print("per deck changes:")
for dk in sorted(decks):
    ch = [(c, cb[(dk, c)], cn[(dk, c)]) for c in classes if cb[(dk, c)] != cn[(dk, c)]]
    if ch: print("  %-26s " % dk + ", ".join("%s %d->%d" % x for x in ch))
key = lambda d: (d["deck"], d["seed"], d["gi"], d["turn"], d["phase"], d["plan"], d["cls"])
kb = collections.Counter(key(d) for d in b); kn = collections.Counter(key(d) for d in n)
opened = [k for k in kn if k not in kb]
dec_b = set(k[:5] for k in kb); 
print("flags opened at decisions also audited in base (by class):", collections.Counter(k[6] for k in opened if k[:5] in dec_b))
print("flags opened at decisions not flagged in base (by class):", collections.Counter(k[6] for k in opened if k[:5] not in dec_b))
dl_b = set(k[:5] for k in kb if k[6] == "DOMINATED-LIFE"); dl_n = set(k[:5] for k in kn if k[6] == "DOMINATED-LIFE")
print("DOMINATED-LIFE decisions: base %d new %d closed %d opened %d" % (len(dl_b), len(dl_n), len(dl_b - dl_n), len(dl_n - dl_b)))
for k in sorted(dl_n): print("   still/new:", k)
