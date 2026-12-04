#!/usr/bin/env python3
"""True-1v1 stage S0: an after-the-fact BRACKET on how much the gauntlet's blockers delay Enchanted Evening's kill
(docs/design/true-1v1-scoping.md section 3.0 and "S0 result").

Inputs (no engine change; one traced re-run of the frozen control-mode games, byte-identical digests):
  * EE's 200 control games, traced (`mtg --batch --game-trace-dir`): per round, the attackers (nonland permanents
    untapped before COMBAT and tapped after it), their power / toughness under Opalescence (and Enchanted Evening),
    the logged ATTACK damage (a check), the non-combat damage, and Parallax Wave's fade counters.
  * The gauntlet's baseline games gi 0..19 per deck, traced the same way: the board at the END of each of its turns
    (names, tapped flags, counters), i.e. the board EE attacks into on its next turn.
  * A stage-2 results file (default the v2 arm (d) `ee-v2-d-results.json`): per pair W, the effect rounds and the
    prefix kills, scored with `control_score.pair_terms` (chain form, the headline) exactly as the report does.

Per pair (EE game e, gauntlet game g, opposite parity) it replays EE's attacks round by round against g's board
(open loop: EE does not re-plan, the gauntlet's own game is not changed) and finds W' = the first round EE's
cumulative damage reaches the passive opponent's starting life. After EE's real kill round it keeps attacking with
its last attack force (minus attackers that died). W' > 15 is unwon (censored to H + 1 like every W).

Policies (POLICIES below; the bracket is [lower, upper], the other three move one axis each):
  * upper (gauntlet favourable): the gauntlet holds back EVERY creature (its own clock's slowdown is ignored) and
    blocks with all of them, one blocker per attacker, biggest attackers first; past the gauntlet's own kill round
    its last board is carried forward.
  * lower (EE favourable, the doc's definition): the gauntlet plays its goldfish line unchanged, so it attacks with
    everything it attacked with; only the creatures still UNTAPPED at the end of its turn block (summoning-sick
    creatures, creatures it chose not to attack with); nothing blocks after its own kill round (its game was over).
  * lower_wave: lower, and before each attack EE spends the fade counters its real Wave still has (a ledger: 5 -
    fading upkeeps - logged activations - the schedule Wave's exiles; the trace snapshot carries no counters).
  * lower_carry / upper_end: lower with the board carried past the kill / upper with nothing past it.
Common to all: blocks use `best blocker per attacker` (survive-and-kill > survive > trade > the cheapest
chump). Damage: no trample on EE's side. A blocker dies to power >= toughness (deathtouch: any damage), an attacker
likewise; first strike / indestructible honoured. Dead attackers / blockers are gone for later rounds. EE's own
schedule effects in that game are applied to the gauntlet board: the Wave + Opalescence loop leaves no blocker from
its round; Parallax Wave alone exiles up to 3 creatures (5 counters, reserve2 headline policy) from its round;
Oblivion Ring the biggest nonland permanent; Calming Verse everything present. Under Opalescence the gauntlet's
non-Aura enchantments block as MV/MV; under Opalescence + Enchanted Evening every gauntlet permanent is MV/MV
(tokens and lands 0/0 die).

Not modelled (each named in the doc): the gauntlet's lifegain, removal and tricks; EE re-planning around blockers
(more Wave use, holding back); gang blocks; anthems / pumps on the gauntlet's creatures (base P/T + counters only);
the gauntlet's slower clock when it holds back (UPPER) -- the race-win share is reported but not corrected for it.

Usage: python3 scripts/true1v1_s0.py --traces DIR --results RESULTS.json [--cards cards.json]
                                     [--baseline-dir DIR] [--out logs/control-mode/true-1v1/s0] [--reps 200]
"""
import argparse
import glob
import json
import math
import os
import random
import re
import sys
from collections import Counter, defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import control_score as cs  # noqa: E402

FORM = "chain"
MAXR = 15
EE_JOB = "enchanted_evening__ctrl"
# name -> (gauntlet holds everything back?, carry its last board past its own kill round?, EE spends idle Wave
# counters on blockers?). The headline bracket is [lower, upper]; the other three isolate one axis each.
POLICIES = {"lower": (False, False, False), "lower_wave": (False, False, True), "lower_carry": (False, True, False),
            "upper_end": (True, False, False), "upper": (True, True, False)}
WAVE_ALONE_EXILES = 3          # 5 fade counters, the reserve2 headline keeps 2


# ------------------------------------------------------------------------------------------------------------------
# Cards
# ------------------------------------------------------------------------------------------------------------------

def mana_value(cost):
    mv = 0
    for sym in re.findall(r"\{([^}]*)\}", cost or ""):
        if sym.isdigit():
            mv += int(sym)
        elif sym in ("X", "Y", "Z"):
            continue
        elif "/" in sym:
            a = sym.split("/")[0]
            mv += int(a) if a.isdigit() else 1
        else:
            mv += 1
    return mv


def strip_notes(t):
    prev = None
    while prev != t:
        prev = t
        t = re.sub(r"\[[^\[\]]*\]", "", t)
    return t


class Cards:
    def __init__(self, path):
        raw = json.load(open(path))
        items = raw["cards"] if isinstance(raw, dict) and "cards" in raw else raw
        if isinstance(items, dict):
            items = list(items.values())
        self.by = {c["name"]: c for c in items}
        self.unknown = Counter()

    # Battlefield names with no cards.json entry (tokens, face-down morphs): P/T from the creating card's text.
    TOKENS = {"Koma's Coil": (3, 3), "Elk": (3, 3), "Kavu Token": (3, 3)}

    def info(self, name):
        c = self.by.get(name)
        if c is None:
            m = re.match(r"^(\d+)/(\d+)\b", name)
            pt = (int(m.group(1)), int(m.group(2))) if m else self.TOKENS.get(name)
            if pt is None and name.endswith("(Face-down)"):
                pt = (2, 2)
            if pt is not None:
                return {"types": ["Creature"], "sub": [], "kw": set(), "p": pt[0], "t": pt[1],
                        "mv": 0, "token": True, "cant_block": False}
            self.unknown[name] += 1
            return None
        kw = {k.lower() for k in (c.get("keywords") or [])}
        text = strip_notes(c.get("oracle_text") or "")
        nm = re.escape(c["name"].split(",")[0])
        cant = bool(re.search(r"(^|\n|\. )(this creature|%s) can't block\b" % nm, text, re.I))
        return {"types": c.get("types") or [], "sub": c.get("subtypes") or [], "kw": kw,
                "p": c.get("power"), "t": c.get("toughness"), "mv": mana_value(c.get("mana_cost")),
                "token": False, "cant_block": cant}


def plus_counters(perm):
    n = 0
    for c in perm.get("counters") or []:
        k = c.get("kind", "")
        if k in ("+1/+1", "p1p1"):
            n += c.get("count", 0)
        elif k in ("-1/-1", "m1m1"):
            n -= c.get("count", 0)
    return n


def as_creature(cards, perm, opal, ee):
    """-> (power, toughness, kw, can_block) if `perm` is a creature that survives SBA under EE's statics, else None.
    opal: the number of Opalescences on EE's side (each animates every OTHER non-Aura enchantment, either side);
    ee: Enchanted Evening on EE's side (every permanent is an enchantment)."""
    if perm.get("isLand"):
        return None
    inf = cards.info(perm.get("cardName", ""))
    if inf is None:
        return None
    types = inf["types"]
    is_ench = ee or "Enchantment" in types
    is_aura = "Aura" in inf["sub"]
    others = opal - (1 if perm.get("cardName") == "Opalescence" else 0)
    animated = is_ench and not is_aura and others > 0
    if animated:
        p = t = 0 if inf["token"] else inf["mv"]
    elif "Creature" in types:
        p, t = inf["p"], inf["t"]
        if p is None or t is None:
            p, t = 1, 1
    else:
        return None
    d = plus_counters(perm)
    p, t = p + d, t + d
    if t <= 0:
        return None
    return p, t, inf["kw"], not inf["cant_block"]


# ------------------------------------------------------------------------------------------------------------------
# Traces
# ------------------------------------------------------------------------------------------------------------------

def phases_by_turn(tr):
    out = defaultdict(list)
    for ph in tr.get("turns") or []:
        out[int(ph["turn"])].append(ph)
    return out


def ee_rounds(tr, cards):
    """EE game -> {start_life, rounds: {r: {"att": [(id, p, t, kw)], "atk_dmg", "noncombat", "wave", "opal", "ee"}},
    "w_trace", "mismatch"}."""
    pt = phases_by_turn(tr)
    recs = tr.get("turns") or []
    start = recs[0]["boardAfter"].get("opponentLife", 20) if recs else 20
    # the life before any damage: undo the first record's own damage
    first_dmg = sum(a.get("damage", 0) for a in (recs[0].get("actions") or []) if a.get("type") == "ATTACK") if recs else 0
    life0 = 20 if start + first_dmg >= 20 else start + first_dmg
    rounds, mism, prev_life, w_trace = {}, 0, life0, None
    prev_board = []
    wave_seen, wave_acts = {}, Counter()     # Wave card id -> first round on board; its logged fade activations
    for r in sorted(pt):
        phs = pt[r]
        att, atk_dmg, wave, opal_n, ee_on = [], 0, 0, 0, False
        before = prev_board
        for ph in phs:
            board = ph["boardAfter"].get("battlefield") or []
            for p in board:
                if p.get("cardName") == "Parallax Wave":
                    wave_seen.setdefault(p["card"], r)
            for act in ph.get("actions") or []:
                if act.get("type") == "ABILITY" and act.get("cardName") == "Parallax Wave":
                    wave_acts[act.get("card")] += 1
            if ph.get("phase") == "COMBAT" and any(a.get("type") == "ATTACK" for a in ph.get("actions") or []):
                names = [p.get("cardName") for p in before]
                opal_n = names.count("Opalescence")
                ee_on = "Enchanted Evening" in names
                untapped = {p["card"]: p for p in before if not p.get("tapped") and not p.get("isLand")}
                for p in board:
                    if p.get("tapped") and p["card"] in untapped:
                        c = as_creature(cards, p, opal_n, ee_on)
                        if c is not None:
                            att.append((p["card"], c[0], c[1], c[2]))
                atk_dmg += sum(a.get("damage", 0) for a in ph["actions"] if a.get("type") == "ATTACK")
                # The trace snapshot carries no fade counters: ledger = 5 - fading upkeeps since it entered -
                # the fade activations EE's own game logged (the replay's schedule Wave exiles are charged in
                # simulate()).
                for p in before:
                    if p.get("cardName") == "Parallax Wave":
                        wave += max(0, 5 - (r - wave_seen.get(p["card"], r)) - wave_acts[p["card"]])
            before = board
        prev_board = before
        life_end = phs[-1]["boardAfter"].get("opponentLife", prev_life)
        total = prev_life - life_end
        if att and sum(a[1] for a in att) != atk_dmg:
            mism += 1
        rounds[r] = {"att": att, "atk_dmg": atk_dmg, "noncombat": total - atk_dmg, "wave": wave}
        if w_trace is None and life_end <= 0:
            w_trace = r
        prev_life = life_end
    return {"life0": life0, "rounds": rounds, "w_trace": w_trace, "mismatch": mism,
            "result_turn": (tr.get("result") or {}).get("turn")}


def gauntlet_boards(tr):
    """Gauntlet game -> {t: battlefield at the END of its turn t} (the last phase record of turn t)."""
    pt = phases_by_turn(tr)
    return {t: (phs[-1]["boardAfter"].get("battlefield") or []) for t, phs in pt.items()}


# ------------------------------------------------------------------------------------------------------------------
# Combat
# ------------------------------------------------------------------------------------------------------------------

def kills(src_p, src_kw, dst_t, dst_kw):
    if "indestructible" in dst_kw:
        return False
    return src_p >= dst_t or ("deathtouch" in src_kw and src_p > 0)


def block_round(attackers, blockers):
    """attackers [(id, p, t, kw)], blockers [(id, p, t, kw)] -> (prevented damage, dead attacker ids, dead blocker
    ids). One blocker per attacker, biggest attackers first; per attacker the best blocker by
    survive-and-kill > survive > trade > the cheapest chump."""
    avail = list(blockers)
    prevented, dead_a, dead_b = 0, set(), set()
    for a in sorted(attackers, key=lambda x: (-x[1], x[0])):
        if not avail or a[1] <= 0:
            continue
        best, bkey = None, None
        for b in avail:
            fs = ("first strike" in b[3] or "double strike" in b[3])
            k_a = kills(b[1], b[3], a[2], a[3])
            b_dies = kills(a[1], a[3], b[2], b[3]) and not (fs and k_a)
            rank = 0 if (k_a and not b_dies) else 1 if not b_dies else 2 if k_a else 3
            key = (rank, b[1] + b[2], b[0])
            if bkey is None or key < bkey:
                best, bkey = b, key
        avail.remove(best)
        prevented += a[1]
        fs = ("first strike" in best[3] or "double strike" in best[3])
        k_a = kills(best[1], best[3], a[2], a[3])
        if k_a:
            dead_a.add(a[0])
        if kills(a[1], a[3], best[2], best[3]) and not (fs and k_a):
            dead_b.add(best[0])
    return prevented, dead_a, dead_b


def removal_plan(effects):
    """EE's schedule effects -> per round what they do to the gauntlet's board (applied at EE's combat of that round
    onward): ("loop", r) no blockers; ("wave", r, ret, n) exile up to n; ("oring", r); ("verse", r)."""
    plan = []
    for e in effects:
        spec, r = e.get("spec", ""), int(e["round"])
        if ":loop" in spec:
            plan.append(("loop", r))
        elif spec.startswith("wave:"):
            m = re.search(r"ret=(\d+)", spec)
            plan.append(("wave", r, int(m.group(1)) if m else r + 5, WAVE_ALONE_EXILES))
        elif spec.startswith("exile_until:") and "nonland:big" in spec:
            plan.append(("oring", r))
        elif "perm:all" in spec:
            plan.append(("verse", r))
    return plan


def simulate(ee, gb, ee_play, effects, cards, policy, maxr=MAXR):
    """-> W' (None = not by maxr) for one pair."""
    life = ee["life0"]
    rounds = ee["rounds"]
    last_r = max(rounds) if rounds else 0
    last_att = []
    for r in sorted(rounds):
        if rounds[r]["att"]:
            last_att = rounds[r]["att"]
    plan = removal_plan(effects)
    dead_a, gone = set(), set()            # EE attacker ids dead; gauntlet ids dead or exiled for good
    wave_spent = 0
    wave_exiled = {}                       # schedule Wave: id -> return round
    g_last = max(gb) if gb else 0
    hold, carry, use_wave = POLICIES[policy]
    cum = 0
    opal_n = ee_on = 0
    for r in range(1, maxr + 1):
        rr = rounds.get(r)
        if rr is not None:
            att = [a for a in rr["att"] if a[0] not in dead_a]
            nonc = rr["noncombat"]
            wave_now = rr["wave"]
        else:
            att = [a for a in last_att if a[0] not in dead_a]
            nonc = 0
            wave_now = 0
        # the board EE attacks into: the gauntlet's board at the end of its previous turn
        gt = r - 1 if ee_play else r
        if gt < 1 or g_last < 1 or (gt > g_last and not carry):
            board = []
        else:
            board = gb.get(min(gt, g_last), [])
        # EE's statics at this combat (from its own last real round's attack set, approximated by the trace board)
        opal_n, ee_on = ee.get("statics", {}).get(min(r, last_r), (0, False)) if last_r else (0, False)
        blk = []
        for p in board:
            pid = p["card"]
            if pid in gone or wave_exiled.get(pid, 0) > r:
                continue
            if not hold and p.get("tapped"):
                continue
            c = as_creature(cards, p, opal_n, ee_on)
            if c is None or not c[3]:
                continue
            blk.append((pid, c[0], c[1], c[2]))
        # EE's schedule effects
        for eff in plan:
            if eff[0] == "loop" and r >= eff[1]:
                blk = []
            elif eff[0] == "verse" and r == eff[1]:
                for p in board:
                    gone.add(p["card"])
                blk = []
            elif eff[0] == "oring" and r == eff[1]:
                cand = [p for p in board if not p.get("isLand") and p["card"] not in gone]
                if cand:
                    big = max(cand, key=lambda p: ((cards.info(p.get("cardName", "")) or {"mv": 0})["mv"], -p["card"]))
                    gone.add(big["card"])
                    blk = [b for b in blk if b[0] != big["card"]]
            elif eff[0] == "wave" and eff[1] <= r < eff[2]:
                left = eff[3] - sum(1 for v in wave_exiled.values() if v == eff[2])
                for b in sorted(blk, key=lambda x: (-x[1], -x[2], x[0]))[:max(0, left)]:
                    wave_exiled[b[0]] = eff[2]
                blk = [b for b in blk if wave_exiled.get(b[0], 0) <= r]
        if use_wave and blk and att:
            avail = max(0, wave_now - wave_spent - len(wave_exiled))
            if avail:
                ranked = sorted(blk, key=lambda x: (-(x[1] + x[2]), x[0]))[:avail]
                wave_spent += len(ranked)
                for b in ranked:
                    gone.add(b[0])
                blk = [b for b in blk if b[0] not in gone]
        prevented, da, db = block_round(att, blk)
        dead_a |= da
        gone |= db
        cum += sum(a[1] for a in att) - prevented + nonc
        if cum >= life:
            return r
    return None


def ee_statics(tr):
    """{round: (Opalescence count, Enchanted Evening on board)} at EE's combat (board before COMBAT)."""
    out = {}
    prev = []
    for r, phs in sorted(phases_by_turn(tr).items()):
        before = prev
        st = None
        for ph in phs:
            if ph.get("phase") == "COMBAT" and st is None:
                names = [p.get("cardName") for p in before]
                st = (names.count("Opalescence"), "Enchanted Evening" in names)
            before = ph["boardAfter"].get("battlefield") or []
        if st is None:
            names = [p.get("cardName") for p in before]
            st = (names.count("Opalescence"), "Enchanted Evening" in names)
        out[r] = st
        prev = before
    return out


# ------------------------------------------------------------------------------------------------------------------
# Scoring and se
# ------------------------------------------------------------------------------------------------------------------

def pair_e(w, rounds, rec, h):
    delays = cs._delays_of(rec, len(rounds), "lock")
    return min(cs.pair_terms(cs.censor_w(w, h), rounds, delays, FORM))


def crossed_boot(blocks, reps, seed):
    """blocks: parity -> [ {deck: {gi: value}} per EE game ]. -> (sd of the two-level mean, {deck: sd}). Resamples
    the EE games within parity and, independently, each deck's gauntlet seeds within parity (each distinct pair
    counted once; the two-way bootstrap is slightly conservative)."""
    rnd = random.Random(seed)
    G = sum(len(v) for v in blocks.values())
    ests, per_deck = [], defaultdict(list)
    for _ in range(reps):
        tot = 0.0
        dk = defaultdict(float)
        for par, games in blocks.items():
            decks = sorted(games[0])
            gw = Counter(rnd.randrange(len(games)) for _ in games)
            for d in decks:
                gis = sorted(games[0][d])
                sw = Counter(rnd.choice(gis) for _ in gis)
                acc = 0.0
                for gi_, c in sw.items():
                    acc += c * sum(m * games[x][d][gi_] for x, m in gw.items())
                tot += acc / (len(gis) * len(decks))
                dk[d] += acc / len(gis)
        ests.append(tot / G)
        for d, v in dk.items():
            per_deck[d].append(v / G)

    def sd(xs):
        m = sum(xs) / len(xs)
        return math.sqrt(sum((x - m) ** 2 for x in xs) / (len(xs) - 1))
    return sd(ests), {d: sd(v) for d, v in per_deck.items()}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--traces", required=True)
    ap.add_argument("--results", required=True)
    ap.add_argument("--cards", default=os.path.join(ROOT, "src/cards/data/cards.json"))
    ap.add_argument("--baseline-dir", default=None, help="ctrl-baseline-v1 tables: k agreement check")
    ap.add_argument("--out", default=os.path.join(ROOT, "logs/control-mode/true-1v1/s0"))
    ap.add_argument("--reps", type=int, default=200)
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    cards = Cards(a.cards)
    res = json.load(open(a.results))
    h = cs.check_horizon(res.get("horizon", cs.DEFAULT_HORIZON))

    # EE games: trace gi = game index
    ee, wcheck = {}, Counter()
    for g in res["games"]:
        gi = g["game"]
        tr = json.load(open(os.path.join(a.traces, "%s_gi%d.json" % (EE_JOB, gi))))
        e = ee_rounds(tr, cards)
        e["statics"] = ee_statics(tr)
        ee[gi] = e
        wcheck["w match" if e["w_trace"] == g["w"] else "w differs"] += 1
        wcheck["attack-sum mismatch rounds"] += e["mismatch"]
    # gauntlet games by (deck, gi)
    gb, k_tr = {}, {}
    decks = sorted({d for g in res["games"] for d in g["gauntlet"]})
    for d in decks:
        for f in glob.glob(os.path.join(a.traces, "%s__base_gi*.json" % d)):
            gi = int(re.search(r"_gi(\d+)\.json$", f).group(1))
            tr = json.load(open(f))
            gb[(d, gi)] = gauntlet_boards(tr)
            k_tr[(d, gi)] = (tr.get("result") or {}).get("turn")
    kcheck = Counter()
    # per pair
    vals = {p: {} for p in POLICIES}
    base = {}
    dw = {p: {} for p in POLICIES}
    races = {p: {} for p in ("base",) + tuple(POLICIES)}
    missing = 0
    for g in res["games"]:
        gi = g["game"]
        w = g.get("w")
        rounds = [int(x["round"]) for x in g["effects"]]
        play = bool(g["on_the_play"])
        for d, recs in g["gauntlet"].items():
            for rec in recs:
                key = (gi, d, rec["gi"])
                board = gb.get((d, rec["gi"]))
                if board is None:
                    missing += 1
                    continue
                kt = k_tr.get((d, rec["gi"]))
                kcheck["k match" if (kt if kt and kt > 0 else None) == rec.get("k") else "k differs"] += 1
                e0 = pair_e(w, rounds, rec, h)
                base[key] = e0
                races["base"][key] = 1.0 if cs.race_win(e0, rec.get("k"), play, h) else 0.0
                for p in POLICIES:
                    w2 = simulate(ee[gi], board, play, g["effects"], cards, p)
                    w2c = cs.censor_w(w2, h)
                    if w is not None and w2 is not None and w2 < w:
                        w2c = cs.censor_w(w, h)          # blocks never speed EE up (model noise guard)
                    e1 = pair_e(w2c, rounds, rec, h)
                    vals[p][key] = e1
                    dw[p][key] = w2c - cs.censor_w(w, h)
                    races[p][key] = 1.0 if cs.race_win(e1, rec.get("k"), play, h) else 0.0

    def two_level(m, keys=None):
        by = defaultdict(lambda: defaultdict(list))
        for (gi, d, sgi), v in m.items():
            by[gi][d].append(v)
        per_game = [cs.two_level_mean(dict(by[gi]))[0] for gi in sorted(by)]
        per_deck = defaultdict(list)
        for gi in by:
            for d, v in by[gi].items():
                per_deck[d].append(sum(v) / len(v))
        return sum(per_game) / len(per_game), {d: sum(v) / len(v) for d, v in per_deck.items()}

    def blocks_of(m):
        par = {g["game"]: bool(g["on_the_play"]) for g in res["games"]}
        tmp = defaultdict(lambda: defaultdict(dict))
        for (gi, d, sgi), v in m.items():
            tmp[gi][d][sgi] = v
        out = defaultdict(list)
        for gi in sorted(tmp):
            out[par[gi]].append(tmp[gi])
        return out

    E0, E0d = two_level(base)
    R0, R0d = two_level(races["base"])
    lines = []
    lines.append("S0 bracket: gauntlet blockers vs Enchanted Evening's kill (form=%s, horizon %d, %d EE games, %d decks)"
                 % (FORM, h, len(res["games"]), len(decks)))
    lines.append("checks: %s; %s; pairs without a gauntlet trace %d; distinct unknown names %d"
                 % (dict(wcheck), dict(kcheck), missing, len(cards.unknown)))
    lines.append("baseline: E %.3f  race win %.1f%%" % (E0, 100 * R0))
    summary = {"E0": E0, "race0": R0, "checks": {**wcheck, **kcheck, "missing": missing},
               "unknown_cards": dict(cards.unknown.most_common(30)), "policies": {}}
    for p in POLICIES:
        E1, E1d = two_level(vals[p])
        R1, R1d = two_level(races[p])
        DW, DWd = two_level(dw[p])
        delta = {k: vals[p][k] - base[k] for k in base}
        DE, DEd = two_level(delta)
        se_de, se_ded = crossed_boot(blocks_of(delta), a.reps, 1)
        se_dw, se_dwd = crossed_boot(blocks_of(dw[p]), a.reps, 2)
        se_e1, _ = crossed_boot(blocks_of(vals[p]), a.reps, 3)
        drace = {k: races[p][k] - races["base"][k] for k in base}
        DR, DRd = two_level(drace)
        se_dr, se_drd = crossed_boot(blocks_of(drace), a.reps, 4)
        # the pairs whose race EE wins at baseline: the only ones where a delay can change the outcome
        won = [k for k in base if races["base"][k] > 0]
        dw_won = sum(dw[p][k] for k in won) / max(1, len(won))
        flips = sum(1 for k in won if races[p][k] == 0) / max(1, len(won))
        summary["policies"][p] = {"E": E1, "se_E": se_e1, "dE": DE, "se_dE": se_de, "dW": DW, "se_dW": se_dw,
                                  "race": R1, "d_race": DR, "se_d_race": se_dr, "dW_baseline_wins": dw_won,
                                  "baseline_wins_lost": flips, "n_baseline_wins": len(won), "per_deck": {d: {"dW": DWd[d], "se_dW": se_dwd[d], "dE": DEd[d],
                                                               "se_dE": se_ded[d], "E0": E0d[d], "E": E1d[d],
                                                               "race0": R0d[d], "race": R1d[d], "d_race": DRd[d],
                                                               "se_d_race": se_drd[d]} for d in decks}}
        lines.append("%-11s W delay %+.3f +- %.3f rounds   E %.3f +- %.3f   dE %+.3f +- %.3f   race win %.1f%% "
                     "(%+.1f +- %.1f pp)   baseline race wins: W delay %+.2f, %.1f%% of them lost"
                     % (p, DW, se_dw, E1, se_e1, DE, se_de, 100 * R1, 100 * DR, 100 * se_dr, dw_won, 100 * flips))
    lines.append("")
    cols = ("lower", "lower_wave", "lower_carry", "upper_end", "upper")
    lines.append("per deck: dE +- se (crossed), and dW for the headline pair; sorted by the upper dE")
    lines.append("%-16s %6s %6s | %s | %13s %13s | %6s %6s %6s"
                 % ("deck", "E0", "race0", " ".join("%13s" % c for c in cols), "dW lower", "dW upper",
                    "r_low", "r_up", "K"))
    P = summary["policies"]
    kd = defaultdict(list)
    for g in res["games"]:
        for d, recs in g["gauntlet"].items():
            kd[d] += [r.get("k") or (MAXR + 1) for r in recs]
    for d in sorted(decks, key=lambda d: -P["upper"]["per_deck"][d]["dE"]):
        x = {c: P[c]["per_deck"][d] for c in cols}
        lines.append("%-16s %6.3f %5.1f%% | %s | %5.2f+-%4.2f %6.2f+-%4.2f | %5.1f%% %5.1f%% %6.2f"
                     % (d, E0d[d], 100 * R0d[d],
                        " ".join("%+6.2f+-%4.2f" % (x[c]["dE"], x[c]["se_dE"]) for c in cols),
                        x["lower"]["dW"], x["lower"]["se_dW"], x["upper"]["dW"], x["upper"]["se_dW"],
                        100 * x["lower"]["race"], 100 * x["upper"]["race"], sum(kd[d]) / len(kd[d])))
    txt = "\n".join(lines)
    print(txt)
    with open(os.path.join(a.out, "s0-bracket.txt"), "w") as f:
        f.write(txt + "\n")
    with open(os.path.join(a.out, "s0-bracket.json"), "w") as f:
        json.dump(summary, f, indent=1)


if __name__ == "__main__":
    main()
