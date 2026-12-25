#!/usr/bin/env python3
"""Classify measure.py output: per pinned turn, does arm P (engine pays each segment, no witnessed pins,
no manual taps) still realise every later human step that arm H (as saved) realises?

Usage: analyze.py <measure.jsonl> [--json out.json] [--examples N]
"""
import collections, json, re, sys

ACT_RE = re.compile(r"\b(activate|act|equip|blink|untap|sacout|crack|tap)\b", re.I)


def nontap(st):
    return (tuple(st["hand"]), tuple(sorted(n for n, _ in st["bfn"])), tuple(st["gy"]))


def diff_desc(a, b):
    """a = H state, b = P state at the same recorded frame."""
    out = []
    ha, hb = collections.Counter(a["hand"]), collections.Counter(b["hand"])
    if ha != hb:
        out.append(f"hand H-only {sorted((ha - hb).elements())} P-only {sorted((hb - ha).elements())}")
    ba = collections.Counter(n for n, _ in a["bfn"])
    bb = collections.Counter(n for n, _ in b["bfn"])
    if ba != bb:
        out.append(f"battlefield H-only {sorted((ba - bb).elements())} P-only {sorted((bb - ba).elements())}")
    ga, gb = collections.Counter(a["gy"]), collections.Counter(b["gy"])
    if ga != gb:
        out.append(f"graveyard H-only {sorted((ga - gb).elements())} P-only {sorted((gb - ga).elements())}")
    if a["life"] != b["life"]:
        out.append(f"life H {a['life']} P {b['life']}")
    if a["olife"] != b["olife"]:
        out.append(f"opp life H {a['olife']} P {b['olife']}")
    return "; ".join(out)


def tapdiff(a, b):
    return sorted(map(tuple, a["bf"])) != sorted(map(tuple, b["bf"]))


def judge(ref, t, pr, arm="p"):
    """-> dict(verdict=...), judged at the END of turn t (the first aligned frame of a later turn, or the terminal):
      same      P realises the turn as H does (possibly paying with different sources; mid-turn differences that
                are gone by the turn's end do not count);
      strand    a human step H made is missing in P: a card P still holds that H no longer does (a dropped cast),
                a NONLAND permanent H has and P lacks, less damage to the opponent (an attack / ping lost), a walk
                failure inside the turn (a recorded plan no longer offered), or a different game outcome;
      resource  every step realised, but a non-renewable payment resource differs (a storage land depleted, a fetch
                cracked, a sacrificed land) -- a lasting cost, not a stranded step this turn;
      cost      every step realised; only OUR life differs (a pain land / life payment vs a free source);
      better    every step realised and P dealt MORE damage than H."""
    H = {f["ri"]: f for f in ref["h"]["frames"]}
    tk = int(t)
    pf = pr["frames"]
    res = {"turn": tk, "kind": pr["kind"], "arm": arm}
    first_tap = None
    for f in pf:
        h = H.get(f["ri"])
        if h is not None and f["turn"] == tk and first_tap is None \
                and h["cur"]["tapped_nums"] != f["cur"]["tapped_nums"]:
            first_tap = f
    res["paid_diff"] = first_tap is not None
    if first_tap is not None:
        res["first_tap"] = {"ri": first_tap["ri"], "phase": first_tap["phase"], "type": first_tap["type"],
                            "H": H[first_tap["ri"]]["cur"]["tapped_nums"], "P": first_tap["cur"]["tapped_nums"]}
    ht = ref["h"].get("terminal")
    last = pf[-1] if pf else None
    hl = H.get(last["ri"]) if last else None
    ended = pr["stopped"] or (pr["kind"] in ("ok", "repaired", "beaten") and pr.get("terminal") == ht)
    if not ended:
        if pr["kind"] in ("ok", "repaired", "beaten", "play"):
            res.update(verdict="strand", sub="outcome",
                       why=f"outcome {pr.get('terminal')} vs H {ht}: {pr['detail'][:300]}")
        else:
            res.update(verdict="strand", sub="walk", why=f"{pr['kind']}: {pr['detail'][:400]}")
        res["at"] = {"ri": last["ri"] if last else None, "turn": last["turn"] if last else None,
                     "phase": last["phase"] if last else None}
        return res
    if last is None or hl is None:
        res.update(verdict="same")
        return res
    a, b = hl["cur"], last["cur"]
    why = diff_desc(a, b)
    res["at"] = {"ri": last["ri"], "turn": last["turn"], "phase": last["phase"], "boundary": bool(last.get("boundary"))}
    p_only_hand = collections.Counter(b["hand"]) - collections.Counter(a["hand"])
    lands = {n for n, _ in a["bfn"] + b["bfn"] if n and any(k in n for k in ("Needle", "Skerry", "Bog", "Tarn", "Heath",
             "Foothills", "Mire", "Delta", "Strand", "Rainforest", "Catacombs", "Wilds", "Landscape", "Verge"))}
    ha = collections.Counter(n for n, _ in a["bfn"])
    hb = collections.Counter(n for n, _ in b["bfn"])
    h_only_perm = [n for n in (ha - hb).elements() if n not in lands]
    if p_only_hand or h_only_perm:
        res.update(verdict="strand", sub="state", why=why)
    elif a["olife"] is not None and b["olife"] is not None and b["olife"] > a["olife"]:
        res.update(verdict="strand", sub="damage", why=why)
    elif a["olife"] != b["olife"]:
        res.update(verdict="better", why=why)
    elif nontap(a) != nontap(b):
        res.update(verdict="resource", why=why)
    elif a["life"] != b["life"]:
        res.update(verdict="cost", why=why)
    else:
        res.update(verdict="same")
    return res


def load(path):
    """Merge pooled task records into one dict per reference: h + p/p0 per turn (arm P run in H's mode)."""
    refs = {}
    prs = collections.defaultdict(dict)
    for line in open(path):
        d = json.loads(line)
        if d["task"] == "h":
            refs[d["path"]] = d
        else:
            prs[d["path"]].setdefault(int(d["task"]), []).append(d)
    out = []
    for pth, r in refs.items():
        r = dict(r)
        r["p"], r["p0"] = {}, {}
        if "skip" not in r:
            for t, lst in prs.get(pth, {}).items():
                m = [x for x in lst if tuple(x["mode"]) == tuple(r["mode"])]
                if not m:
                    r.setdefault("missing_mode", []).append(t)
                    continue
                x = m[-1]
                if "p" in x:
                    r["p"][str(t)] = x["p"]
                if "p0" in x:
                    r["p0"][str(t)] = x["p0"]
        out.append(r)
    return out


def main():
    rows = load(sys.argv[1])
    skipped = [r for r in rows if "skip" in r]
    used = [r for r in rows if "skip" not in r]
    print(f"references: {len(rows)}  replayed (arm H good): {len(used)}  skipped: {len(skipped)}")
    mm = [r["path"] for r in used if r.get("missing_mode")]
    if mm:
        print(f"WARNING: {len(mm)} references need --redo-modes (arm H not plain): {mm[:5]}")
    per = collections.defaultdict(collections.Counter)
    allj = []
    for r in used:
        for arm in ("p", "p0"):
            for t, pr in r.get(arm, {}).items():
                j = judge(r, t, pr, arm)
                j["path"] = r["path"]
                j["deck"] = r["deck"]
                j["manual_tap"] = t in r["taps"]
                j["need"] = t in r["needs"]
                allj.append(j)
                if arm == "p":
                    per[r["deck"]][j["verdict"]] += 1
                    per["ALL"][j["verdict"]] += 1
    for d in sorted(per):
        print(d, dict(per[d]))
    if "--json" in sys.argv:
        json.dump({"judged": allj, "skipped": [(r["path"], r["skip"]) for r in skipped],
                   "refs": [{"path": r["path"], "deck": r["deck"], "mode": r["mode"], "kind": r["h"]["kind"],
                             "turns": r["turns"]} for r in used]},
                  open(sys.argv[sys.argv.index("--json") + 1], "w"), indent=1)
    for j in allj:
        if j["verdict"] != "same":
            print(j["arm"], j["verdict"], j.get("sub"), j["path"], "T", j["turn"], j.get("at"), "|",
                  j.get("why", "")[:300])


if __name__ == "__main__":
    main()
