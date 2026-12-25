#!/usr/bin/env python3
"""Exposure census (from the recordings alone, no engine): for every human turn, every mana-spending step
committed in a LATER segment than the turn's first paid commit, classified by why the first payment could
not know it under today's viewer:

  0a  the object existed at the first commit, same main phase, no hidden event between: expressible in one
      queue today (the human split the line by choice or at a breakpoint);
  0b  as 0a but in a later main phase (combat between; the viewer queue is per main phase);
  1   the object did not exist at the first commit but was KNOWN: a permanent cast / token made this turn
      then activated, a card tutored (named search) or returned from the graveyard, then cast;
  2   a card already in hand at the first commit, cast after a hidden event (a draw / look / reveal);
  3   a card that was not in hand at the first commit and arrived by an unknown draw.

Output: JSON list of per-turn records (stdout summary).
Usage: census.py [--json out.json] [refs...]
"""
import collections, glob, json, os, re, sys

LOOK_TYPES = {"dig", "scry", "reorder", "surveil", "dredge", "expressive_iteration", "rummage", "free_cast"}
TOKEN_NUM = 1000          # deck cards are numbered from 0; tokens / spawns / specials sit far above


def tkey(d):
    v = d.get("turn_seq")
    return v if v is not None else d.get("turn")


def chosen_plan(e):
    dec = e["decision"]
    ch = e.get("chosen")
    ch = ch[0] if isinstance(ch, list) and ch else ch
    if not isinstance(ch, int) or ch < 0:
        return None
    for p in dec.get("plans") or []:
        if p.get("index") == ch:
            return p
    pl = dec.get("plans") or []
    if pl and "index" not in pl[0] and 0 <= ch < len(pl):
        return pl[ch]
    return None


def spends(a, hand_cost):
    if "landsedge" in a or a.get("sacout") or a.get("sac_mana"):
        return False
    if a.get("activate"):
        c = a.get("activation_cost")
        if c is None:
            return a.get("cost_pips") not in (None, "")  # unknown: count it only if pips are stated
        return bool(re.search(r"\{[^0}]", c)) or bool(re.search(r"\{[1-9X]", c))
    c = hand_cost.get(a.get("card"))
    if c is None:
        return True
    return c not in ("", "{0}")


def census_ref(path):
    ref = json.load(open(path))
    decs = ref["decisions"]
    deck = os.path.relpath(path, "references").split("/")[0]
    out = []
    # Group by turn, keeping every decision (events live on all frames).
    by_turn = collections.OrderedDict()
    for i, e in enumerate(decs):
        t = tkey(e["decision"])
        if isinstance(t, int):
            by_turn.setdefault(t, []).append(i)
    for t, idxs in by_turn.items():
        commits = []
        for i in idxs:
            e = decs[i]
            if e["decision"].get("type") != "main_phase":
                continue
            p = chosen_plan(e)
            if p is None or not (p.get("actions") or p.get("casts")):
                continue
            commits.append((i, p))
        rec = {"path": path, "deck": deck, "turn": t, "ncommits": len(commits), "steps": []}
        if len(commits) < 2:
            out.append(rec)
            continue
        i1, p1 = commits[0]
        f1 = decs[i1]["decision"]
        me1 = f1.get("me") or {}
        hand1 = collections.Counter(c.get("name") for c in me1.get("hand") or [])
        bf1_nums = {pp.get("num") for pp in me1.get("battlefield") or []}
        bf1_names = collections.Counter(pp.get("name") for pp in me1.get("battlefield") or [])
        gy1 = collections.Counter(c.get("name") if isinstance(c, dict) else str(c) for c in me1.get("graveyard") or [])
        lib1 = me1.get("library_size")
        cast_turn = collections.Counter()
        # The first commit's own casts leave the hand: a later cast of another copy needs a copy still in hand.
        for a in p1.get("actions") or []:
            if not a.get("activate"):
                cast_turn[a.get("card")] += 1
            if not a.get("activate") and a.get("card") in hand1 and hand1[a.get("card")] > 0:
                hand1[a.get("card")] -= 1
        for i, p in commits[1:]:
            fk = decs[i]["decision"]
            mek = fk.get("me") or {}
            libk = mek.get("library_size")
            handk = collections.Counter(c.get("name") for c in mek.get("hand") or [])
            hand_cost = {c.get("name"): c.get("cost") for c in mek.get("hand") or []}
            # What happened between the first commit and this frame (each frame carries what happened since the last).
            evs, drawn, looks = [], collections.Counter(), 0
            for j in range(i1 + 1, i + 1):
                dj = decs[j]["decision"]
                evs += [x.get("text", "") for x in (dj.get("events") or [])
                        if not x.get("text", "").startswith("opponent")]
                for dr in dj.get("drew") or []:
                    drawn[dr.get("card")] += 1
                if dj.get("type") in LOOK_TYPES and not (j == i1 + 1 and False):
                    looks += 1
            putback = " ".join(x for x in evs if "put back on top" in x)
            lib_drop = (lib1 - libk) if isinstance(lib1, int) and isinstance(libk, int) else 0
            hidden = bool(drawn) or looks > 0
            known_out = 0
            phase_cross = fk.get("phase") != f1.get("phase")
            for a in p.get("actions") or []:
                name = a.get("card")
                if not a.get("activate"):
                    cast_turn[name] += 1
                if not spends(a, hand_cost):
                    continue
                kind = "act" if a.get("activate") else "cast"
                if kind == "act":
                    src = a.get("src_num")
                    existed = (src in bf1_nums) if isinstance(src, int) else (bf1_names.get(name, 0) > 0)
                    if existed:
                        cls = "2" if hidden else ("0b" if phase_cross else "0a")
                    else:
                        cls = "1"
                else:
                    if hand1.get(name, 0) > 0:
                        hand1[name] -= 1
                        cls = "2" if hidden else ("0b" if phase_cross else "0a")
                    elif drawn.get(name, 0) > 0 and name not in putback:
                        drawn[name] -= 1
                        cls = "3"   # arrived by a draw of an unknown card
                    elif a.get("cast_card_number") or a.get("exile_cast_source_number") or "(" in (name or ""):
                        cls = "other"   # cast from exile / the top / a face: not a hand card
                    else:
                        cls = "1"   # arrived knowingly: a named tutor, a graveyard return, a known top card (put back),
                                    # or back in hand after an earlier cast this turn (buyback / bounce)
                rec["steps"].append({"commit": i, "phase": fk.get("phase"), "ord": fk.get("main_ordinal"),
                                     "card": name, "kind": kind, "verb": a.get("verb"), "class": cls,
                                     "hidden": hidden, "lib_drop": lib_drop, "known_out": known_out})
        out.append(rec)
    return out


def main():
    args = [a for a in sys.argv[1:]]
    jout = None
    if "--json" in args:
        k = args.index("--json")
        jout = args[k + 1]
        del args[k:k + 2]
    refs = args or sorted(glob.glob("references/**/claude_s*_gi*.json", recursive=True))
    allr = []
    for p in refs:
        allr += census_ref(p)
    tot = collections.Counter()
    turns_cls = collections.Counter()
    for r in allr:
        tot["turns"] += 1
        if r["ncommits"] >= 1:
            tot["turns with a paid commit"] += 1
        if r["ncommits"] >= 2:
            tot["turns with >=2 paid commits"] += 1
        cs = {s["class"] for s in r["steps"]}
        for c in cs:
            turns_cls[c] += 1
        for s in r["steps"]:
            tot["later-segment steps class " + s["class"]] += 1
    for k, v in sorted(tot.items()):
        print(f"{k}: {v}")
    for k, v in sorted(turns_cls.items()):
        print(f"turns exposed to class {k}: {v}")
    if jout:
        json.dump(allr, open(jout, "w"), indent=0)


if __name__ == "__main__":
    main()
