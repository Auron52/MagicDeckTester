#!/usr/bin/env python3
"""Dump one arm-P case: the turn's recorded commits and H vs P per aligned frame. usage: dump_case.py <full.jsonl> <ref path> <turn>"""
import json, sys
sys.path.insert(0, __file__.rsplit("/", 1)[0])
import analyze
rows = {r["path"]: r for r in analyze.load(sys.argv[1])}
path, t = sys.argv[2], int(sys.argv[3])
r = rows[path]
ref = json.load(open(path))
names = {}
for e in ref["decisions"]:
    for pp in (e["decision"].get("me") or {}).get("battlefield") or []:
        names[pp.get("num")] = pp.get("name")
print("pins", {k: v for k, v in r["pins"].items() if k.startswith(f"({t},")}, "taps", r["taps"].get(str(t)), "needs", r["needs"].get(str(t)))
for i, e in enumerate(ref["decisions"]):
    d = e["decision"]
    tk = d.get("turn_seq") if d.get("turn_seq") is not None else d.get("turn")
    if tk != t:
        continue
    ch = e.get("chosen"); ch0 = ch[0] if isinstance(ch, list) and ch else ch
    summ = None
    if d.get("type") == "main_phase":
        p = [x for x in d.get("plans") or [] if x.get("index") == ch0]
        summ = p[0]["summary"] if p else ch0
    else:
        o = [x for x in d.get("options") or [] if x.get("index") == ch0]
        summ = (o[0].get("label") or o[0].get("summary")) if o else ch0
    ev = [x.get("text", "")[:90] for x in d.get("events") or [] if not x.get("text", "").startswith("opponent")]
    print(f"  dec{i} {d.get('type')} {d.get('phase')} ord={d.get('main_ordinal')} src={d.get('source')} -> {summ!s:.160} co={e.get('cast_order')} ev={ev}")
H = {f["ri"]: f for f in r["h"]["frames"]}
pr = r["p"][str(t)]
print("P kind", pr["kind"], pr["detail"][:300])
for f in pr["frames"]:
    h = H.get(f["ri"])
    def tn(x): return [f"{names.get(n, n)}#{n}" for n in x]
    print(f"  ri{f['ri']} T{f['turn']} {f['phase']} {f['type']} {f['src']} B={f.get('boundary', False)}")
    print(f"     H tapped {tn(h['cur']['tapped_nums']) if h else None} life {h['cur']['life'] if h else None}/{h['cur']['olife'] if h else None}")
    print(f"     P tapped {tn(f['cur']['tapped_nums'])} life {f['cur']['life']}/{f['cur']['olife']}")
    if h:
        dd = analyze.diff_desc(h["cur"], f["cur"])
        if dd: print("     DIFF", dd)
