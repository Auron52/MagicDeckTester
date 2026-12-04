#!/usr/bin/env python3
"""Inventory of the control-mode gauntlet's interactive cards (true-1v1 scoping, 2026-12-04).

Reads every goldfish-enabled suite deck (control_gauntlet.gauntlet()), its MAIN deck, and src/cards/data/cards.json
(oracle text with the repo's bracketed engine notes stripped), and tags each nonland card with the interaction
classes that matter against Enchanted Evening (EE). Pure read; no engine run.

Weights: P(at least one copy seen by round r) is hypergeometric over 7 + r - 1 cards (play/draw averaged as +0.5),
castable when mana value <= r (a land per turn, no ramp). Mulligans ignored. A per-class "deck-round exposure"
sums, over the 65 decks at equal weight, P(the deck has >= 1 castable card of that class by round r).

Usage: python3 scripts/true1v1_inventory.py [--round 4] [--json out.json] [--cards]
"""
import argparse
import json
import math
import os
import re
import sys
from collections import defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import control_gauntlet as cg  # noqa: E402

# class -> (regex over stripped oracle text, description). Order is reporting order.
CLASSES = [
    ("sweeper", r"destroy all (creatures|nonland permanents|permanents|other creatures|non)|exile all (creatures|nonland)"
                r"|all creatures get -|deals? \d+ damage to each (creature|other creature)|each creature gets -"
                r"|return all (creatures|nonland permanents)", "mass creature removal (hits every Opalescence body)"),
    ("ench_art_removal", r"destroy (target|up to \w+ target) (artifact|enchantment|nonland permanent|permanent)"
                         r"|(destroy|exile) target (artifact, enchantment|artifact or enchantment|enchantment)"
                         r"|destroy all (artifacts|enchantments)|exile target nonland permanent"
                         r"|destroy target (artifact, )?(enchantment|creature or enchantment)",
     "removes an enchantment (Wave, Opalescence, O-Ring; every EE permanent under Enchanted Evening)"),
    ("creature_removal", r"(destroy|exile) (target|up to \w+ target) (\w+ )?creature|target creature gets -\d"
                         r"|deals? (\d+|x|that much|damage equal to [^.]*) damage to (any target|target creature|"
                         r"another target|target creature or|any one target|up to)|fights? (target|up to|another)"
                         r"|(destroy|exile) target (attacking|blocking|tapped)",
     "spot removal that can hit an Opalescence body or a harness body"),
    ("counter", r"counter target", "counterspell"),
    ("bounce", r"return (target|up to \w+ target) (creature|nonland permanent|permanent|artifact or enchantment)[^.]*"
               r"(owner's|owners') hand", "bounce (Wave / Opalescence / a body)"),
    ("discard", r"(target|each) (player|opponent)s? discards?|target opponent reveals .*hand", "hand disruption"),
    ("tap", r"tap (target|up to \w+ target|all) (creature|permanent)", "tapper (taps EE's attackers/blockers)"),
    ("land_destruction", r"destroy (target|all) (\w+ )?lands?\b|sacrifices? (a|two|three) lands?", "land destruction"),
    ("lifegain", r"you gain (\d+|x|that much) life|gain (\d+|x) life", "raises EE's required damage"),
    ("fog", r"prevent all combat damage", "fog"),
    ("evasion_protection", r"\bhexproof\b|\bshroud\b|protection from|\bward\b", "dodges Wave / spot removal"),
    ("pump_trick", r"^$", "instant pump (type-gated below)"),
    ("flicker", r"exile (target|another target|up to \w+ target) [^.]*then return|return (it|that card) to the "
                r"battlefield", "blink / save from exile"),
]
PUMP = re.compile(r"target creature (you control )?gets \+\d+/\+\d+|creatures you control get \+\d+/\+\d+")


def strip_notes(t):
    prev = None
    while prev != t:
        prev = t
        t = re.sub(r"\[[^\[\]]*\]", "", t)
    return t.lower()


def mana_value(cost):
    mv = 0
    for sym in re.findall(r"\{([^}]*)\}", cost or ""):
        if sym.isdigit():
            mv += int(sym)
        elif sym.upper() in ("X", "Y"):
            continue
        else:
            mv += 1
    return mv


def parse_deck(path):
    out = defaultdict(int)
    txt = open(path, encoding="utf-8").read()
    if path.endswith(".cod"):
        m = re.search(r'<zone name="main">(.*?)</zone>', txt, re.S)
        for n, name in re.findall(r'number="(\d+)" name="([^"]+)"', m.group(1) if m else ""):
            out[name] += int(n)
    else:
        for line in txt.splitlines():
            line = line.strip()
            if not line or line.startswith("#") or line.startswith("//"):
                continue
            if line.lower().startswith("sideboard") or line.lower().startswith("sb:"):
                break
            m = re.match(r"(\d+)x?\s+(.+)$", line)
            if m:
                out[m.group(2).strip()] += int(m.group(1))
    return out


def p_seen(n, deck, seen):
    if n <= 0:
        return 0.0
    if seen >= deck:
        return 1.0
    miss = math.comb(deck - n, seen) / math.comb(deck, seen) if deck - n >= seen else 0.0
    return 1.0 - miss


def p_seen_any(ns, deck, seen):
    return p_seen(sum(ns), deck, seen)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rounds", default="3,4,5,6")
    ap.add_argument("--json")
    ap.add_argument("--cards", action="store_true", help="print every tagged card")
    a = ap.parse_args()
    rounds = [int(x) for x in a.rounds.split(",")]
    cards = {c["name"]: c for c in json.load(open(os.path.join(ROOT, "src/cards/data/cards.json")))["cards"]}
    g = cg.gauntlet(ROOT)
    per_class_cards = defaultdict(lambda: defaultdict(lambda: [0, set(), 0, ""]))  # cls -> card -> [copies, decks, mv]
    exposure = {r: defaultdict(float) for r in rounds}
    deck_rows = {}
    creature_share = {}
    missing = set()
    for key, v in sorted(g.items()):
        deck = parse_deck(os.path.join(ROOT, v["deck"]))
        size = sum(deck.values())
        by_cls = defaultdict(list)  # cls -> [(copies, mv, name)]
        ncreat = 0
        nland = 0
        for name, n in deck.items():
            c = cards.get(name) or cards.get(name.split(" // ")[0])
            if c is None:
                missing.add(name)
                continue
            types = [t.lower() for t in c.get("types", [])]
            if "land" in types:
                nland += n
                continue
            if "creature" in types:
                ncreat += n
            text = strip_notes(c.get("oracle_text", ""))
            kws = " ".join(k.lower() for k in c.get("keywords", []))
            mv = mana_value(c.get("mana_cost", ""))
            inert = bool((c.get("parameters") or {}).get("goldfish_inert"))
            for cls, rx, _ in CLASSES:
                hit = False
                if cls == "pump_trick":
                    hit = "instant" in types and bool(PUMP.search(text))
                elif cls == "evasion_protection":
                    hit = bool(re.search(rx, text + " " + kws)) and "creature" in types
                else:
                    hit = bool(re.search(rx, text))
                if hit:
                    by_cls[cls].append((n, mv, name))
                    e = per_class_cards[cls][name]
                    e[0] += n
                    e[1].add(key)
                    e[2] = mv
                    e[3] = "INERT" if inert else ""
        creature_share[key] = (ncreat, size - nland, nland, size)
        row = {}
        for cls, _, _ in CLASSES:
            lst = by_cls.get(cls, [])
            row[cls] = sum(n for n, _, _ in lst)
            for r in rounds:
                seen = 7 + r - 1 + 0.5
                pc = p_seen_any([n for n, mv, _ in lst if mv <= r], size, int(round(seen)))
                exposure[r][cls] += pc / len(g)
        deck_rows[key] = row
    # report
    print("gauntlet decks: %d; cards not in cards.json: %d %s" % (len(g), len(missing), sorted(missing)[:8]))
    print("\nPer class: decks holding >=1, total copies, and mean P(deck has a castable copy by round r), equal deck weight")
    print("%-20s %5s %6s  %s" % ("class", "decks", "copies", "  ".join("r%d" % r for r in rounds)))
    for cls, _, desc in CLASSES:
        nd = sum(1 for k in deck_rows if deck_rows[k][cls] > 0)
        cp = sum(deck_rows[k][cls] for k in deck_rows)
        print("%-20s %5d %6d  %s   %s" % (cls, nd, cp, "  ".join("%.2f" % exposure[r][cls] for r in rounds), desc))
    cs = [creature_share[k][0] / max(1, creature_share[k][1]) for k in creature_share]
    print("\ncreature share of nonland cards: mean %.2f; decks with >= 12 creatures: %d / %d" % (
        sum(cs) / len(cs), sum(1 for k in creature_share if creature_share[k][0] >= 12), len(creature_share)))
    if a.cards:
        for cls, _, _ in CLASSES:
            items = sorted(per_class_cards[cls].items(), key=lambda kv: -kv[1][0])
            print("\n[%s] %d cards" % (cls, len(items)))
            for name, (n, decks, mv, inert) in items:
                print("  %2d  mv%d  %-34s %s %s" % (n, mv, name, ",".join(sorted(decks)), inert))
    if a.json:
        json.dump({"decks": deck_rows, "creatures": creature_share,
                   "exposure": {r: dict(exposure[r]) for r in rounds},
                   "cards": {cls: {n: [e[0], sorted(e[1]), e[2], e[3]] for n, e in d.items()}
                             for cls, d in per_class_cards.items()}}, open(a.json, "w"), indent=1)


if __name__ == "__main__":
    main()
