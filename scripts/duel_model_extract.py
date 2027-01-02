#!/usr/bin/env python3
"""spd-model: extract one row per NC-K root decision from duel replay traces (docs/design/duel-spd-model.md).

usage: duel_model_extract.py OUT.jsonl SET=<trace dir> [SET=<trace dir> ...] [--cards cards.json]

Reads every <job>_gi<N>_duel.json (format duel-replay-1) and splits each step's `why` lines into decisions (a decision
starts at "NC-K world 0 (the side's own view)"). Per decision it records:
  * per world k: the own search's proposal text (the "found ..." summary), its win turn (99 = no win), the committed
    pass's root option count, the pass count and depth;
  * the vote (when one ran): candidates (key, per-world values with None = unscored, dropped flag, played flag), the
    played index, completeness rounds, and the count of stage-2 restricted searches ("NC-K score:" lines);
  * the public + own-hand state features at the step (boards are the state BEFORE the step's action);
  * the game result (winner) for outcome labels.
Pure parsing; no engine. Rows whose vote table cannot be parsed keep vote=None and voted=True.
"""
import glob
import json
import os
import re
import sys

RE_WORLD = re.compile(r"^\[fd\] (\w) T(\d+) NC-K world (\d+)(?: \((?:[^)]*)\))?: its own search's proposal -- "
                      r"(.*?) d(\d+): (\d+) passes, committed pass (\d+); found (.*)$")
RE_FOUND_WIN = re.compile(r"^(.*) \(win T(\d+)\)$")
RE_PASSES = re.compile(r"(\d+)=d(\d+)/([\w-]+)/(\d+) opts/([^,*]*?)(\*?)(?:,|$)")
RE_VOTE = re.compile(r"NC-K vote over (\d+) worlds, (\d+) candidates \((\d+) completeness rounds?\): PLAYED candidate "
                     r"(-?\d+) \{(.*)\}$")
RE_CAND = re.compile(r"^\s+cand (\d+) \{(.*)\} per-world win:((?: (?:T\d+|nw|-))*)\s*(.*)$")
RE_SCORE = re.compile(r"NC-K score: candidate (\d+) \{.*\} on world (\d+)")
NW = 99


def load_cards(path):
    if not path or not os.path.exists(path):
        return {}
    data = json.load(open(path))
    out = {}
    for c in data.get("cards", []):
        cost = c.get("mana_cost") or ""
        cmc = 0
        for sym in re.findall(r"\{([^}]*)\}", cost):
            if sym.isdigit():
                cmc += int(sym)
            elif sym not in ("X", "Y"):
                cmc += 1
        out[c["name"]] = {
            "types": c.get("types", []),
            "power": c.get("power") if isinstance(c.get("power"), int) else 0,
            "tough": c.get("toughness") if isinstance(c.get("toughness"), int) else 0,
            "cmc": cmc,
            "kw": [k.lower() for k in c.get("keywords", [])],
            "instant": "Instant" in c.get("types", []),
        }
    return out


def zone_feats(side, cards, prefix):
    bf = side.get("battlefield", [])
    hand = side.get("hand", [])
    f = {}
    lands = [p for p in bf if p.get("isLand")]
    nonl = [p for p in bf if not p.get("isLand")]
    cre = [p for p in nonl if "Creature" in cards.get(p.get("cardName"), {}).get("types", [])]
    f[prefix + "life"] = side.get("life", 20)
    f[prefix + "lands"] = len(lands)
    f[prefix + "untapped_lands"] = sum(1 for p in lands if not p.get("tapped"))
    f[prefix + "nonland"] = len(nonl)
    f[prefix + "creatures"] = len(cre)
    f[prefix + "power"] = sum(cards.get(p.get("cardName"), {}).get("power", 0) for p in cre)
    f[prefix + "tough"] = sum(cards.get(p.get("cardName"), {}).get("tough", 0) for p in cre)
    f[prefix + "evasive"] = sum(1 for p in cre if {"flying", "islandwalk", "unblockable", "trample"} &
                                set(cards.get(p.get("cardName"), {}).get("kw", [])))
    f[prefix + "hand"] = len(hand)
    f[prefix + "library"] = side.get("library", 0) if isinstance(side.get("library"), int) else len(side.get("library", []))
    f[prefix + "gy"] = len(side.get("graveyard", []))
    return f


def hand_feats(side, cards, lands_on_bf):
    hand = side.get("hand", [])
    f = {}
    hl = [h for h in hand if "Land" in cards.get(h.get("cardName"), {}).get("types", [])]
    sp = [h for h in hand if h not in hl]
    f["own_hand_lands"] = len(hl)
    f["own_hand_spells"] = len(sp)
    avail = lands_on_bf + (1 if hl else 0)
    f["own_castable"] = sum(1 for h in sp if cards.get(h.get("cardName"), {}).get("cmc", 9) <= avail)
    f["own_castable_now"] = sum(1 for h in sp if cards.get(h.get("cardName"), {}).get("cmc", 9) <= lands_on_bf)
    f["own_instants"] = sum(1 for h in sp if cards.get(h.get("cardName"), {}).get("instant"))
    f["own_hand_creatures"] = sum(1 for h in sp if "Creature" in cards.get(h.get("cardName"), {}).get("types", []))
    f["own_distinct_spells"] = len({h.get("cardName") for h in sp})
    f["own_distinct_lands"] = len({h.get("cardName") for h in hl})
    return f


def parse_decisions(why):
    """Split one step's why lines into decision blocks (lists of lines)."""
    blocks, cur = [], None
    for ln in why:
        if "NC-K world 0 (" in ln and ln.startswith("[fd]"):
            if cur:
                blocks.append(cur)
            cur = [ln]
        elif cur is not None:
            cur.append(ln)
    if cur:
        blocks.append(cur)
    return blocks


def parse_block(lines):
    worlds = {}
    vote = None
    n_score = 0
    score_cells = set()
    i = 0
    last_world = None
    side = turn = None
    while i < len(lines):
        ln = lines[i]
        m = RE_WORLD.match(ln)
        if m:
            side, turn, k = m.group(1), int(m.group(2)), int(m.group(3))
            found = m.group(8)
            fm = RE_FOUND_WIN.match(found)
            if fm:
                prop, wt = fm.group(1).strip(), int(fm.group(2))
            else:
                prop, wt = "<none>", NW
            worlds[k] = {"prop": prop, "wt": wt, "depth": int(m.group(5)), "passes": int(m.group(6)),
                         "kind": m.group(4), "opts": None, "adaptive": "adaptive" in ln}
            last_world = k
            if i + 1 < len(lines) and "passes:" in lines[i + 1]:
                for pm in RE_PASSES.finditer(lines[i + 1].split("passes:", 1)[1]):
                    if pm.group(6) == "*":
                        worlds[k]["opts"] = int(pm.group(4))
                        worlds[k]["cpass_leaf"] = pm.group(3)
                        worlds[k]["cpass_depth"] = int(pm.group(2))
            i += 1
            continue
        m = RE_SCORE.search(ln)
        if m and ln.startswith("[fd]"):
            n_score += 1
            score_cells.add((int(m.group(1)), int(m.group(2))))
            i += 1
            continue
        m = RE_VOTE.search(ln)
        if m and ln.startswith("[fd]"):
            vote = {"K": int(m.group(1)), "ncand": int(m.group(2)), "rounds": int(m.group(3)),
                    "played": int(m.group(4)), "played_key": m.group(5), "cands": []}
            j = i + 1
            while j < len(lines):
                cm = RE_CAND.match(lines[j])
                if not cm:
                    break
                vals = []
                for t in cm.group(3).split():
                    vals.append(int(t[1:]) if t.startswith("T") else (NW if t == "nw" else None))
                rest = cm.group(4)
                vote["cands"].append({"c": int(cm.group(1)), "key": cm.group(2), "vals": vals,
                                      "played": "<= PLAYED" in rest, "bound": "sound bound" in rest,
                                      "absent": "not playable" in rest, "dropped": "dropped" in rest,
                                      "note": rest[:80]})
                j += 1
            i = j
            continue
        i += 1
    return side, turn, worlds, vote, n_score, sorted(score_cells)


def main():
    args = sys.argv[1:]
    cards_path = None
    if "--cards" in args:
        ix = args.index("--cards")
        cards_path = args[ix + 1]
        del args[ix:ix + 2]
    out = args[0]
    sets = [a.split("=", 1) for a in args[1:]]
    cards = load_cards(cards_path)
    n_rows = 0
    with open(out, "w") as fo:
        for label, d in sets:
            for fn in sorted(glob.glob(os.path.join(d, "*_duel.json"))):
                try:
                    g = json.load(open(fn))
                except Exception:
                    continue
                job = g.get("job", "")
                parts = job.split("__")
                if len(parts) < 3:
                    continue
                deck = {"A": parts[-3], "B": parts[-2]}
                arm = "__".join(parts[:-3])
                res = g.get("result", {}) or {}
                winner = res.get("winner")
                onplay = {s: bool((g.get("sides", {}).get(s) or {}).get("onPlay")) for s in ("A", "B")}
                for st in g.get("steps", []):
                    why = st.get("why") or []
                    if not any("NC-K world 0 (" in l for l in why):
                        continue
                    for bi, blk in enumerate(parse_decisions(why)):
                        side, turn, worlds, vote, n_score, cells = parse_block(blk)
                        if side not in ("A", "B") or 0 not in worlds:
                            continue
                        opp = "B" if side == "A" else "A"
                        b = st.get("boards", {})
                        feats = {}
                        feats.update(zone_feats(b.get(side, {}), cards, "own_"))
                        feats.update(zone_feats(b.get(opp, {}), cards, "opp_"))
                        feats.update(hand_feats(b.get(side, {}), cards, feats["own_lands"]))
                        row = {"set": label, "job": job, "arm": arm, "gi": g.get("gi"), "seq": st.get("seq"),
                               "blk": bi, "kind": st.get("kind"), "phase": st.get("phase"),
                               "round": st.get("round"), "turn": turn, "side": side, "deck": deck[side],
                               "opp": deck[opp], "on_play": onplay.get(side), "winner": winner,
                               "won": (winner == side) if winner in ("A", "B") else None,
                               "worlds": [worlds[k] for k in sorted(worlds)], "vote": vote,
                               "n_score": n_score, "cells": cells, "feats": feats}
                        fo.write(json.dumps(row) + "\n")
                        n_rows += 1
    print(f"wrote {n_rows} decisions to {out}")


if __name__ == "__main__":
    main()
