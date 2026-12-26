#!/usr/bin/env python3
"""Offline mirror of the Enchanted Evening duel hand evaluator (src/ai/duel/EeHandEval.h).

docs/design/duel-keep-policy-proposal.md. The SAME evaluator ranks a cleanup discard, picks the London bottom and decides
keep/mulligan (keep the current hand iff v(hand) >= W(m+1), W = the expected value of mulliganing, computed by Monte
Carlo over fresh 7s with the same evaluator choosing the bottom). This script reproduces it in python to report keep
rates against the old profile rule (min/max lands, curve_check two_drop, keep at 4) per opponent, and prints example
hands where the two disagree. It must stay in step with EeHandEval.h: test/unit/test_duel_ee_handeval.cpp pins the C++
values on fixed hands, and this script's --selftest prints the same hands for comparison.

Usage: python3 scripts/duel_ee_handeval_offline.py [--cards CARDS.json] [--n 20000] [--seed 1] [--selftest]
"""
import argparse, itertools, json, random, re, sys
from collections import Counter

ROOT = __file__.rsplit('/scripts/', 1)[0]
DECKS = {
    'Stompy': 'decks/Stompy Surprise/Stompy Surprise.cod',
    'Merfolk': 'decks/Merfolk/Merfolk.cod',
    'Cyclone': 'decks/Unpredictable Cyclone/Unpredictable Cyclone.cod',
    'MBurn': 'decks/Midrange Burn/Midrange Burn.cod',
}
EE_DECK = 'decks/Enchanted Evening/Enchanted Evening.cod'
LOCK_PIECES = {'Cyclone': {'Unpredictable Cyclone'}}   # the opponent duel class's IsLockOrComboPiece names

def load_cod(path):
    txt = open(f'{ROOT}/{path}').read()
    main = txt.split('<zone name="main">')[1].split('</zone>')[0]
    return [(m.group(2), int(m.group(1))) for m in re.finditer(r'number="(\d+)" name="([^"]+)"', main)]

def pips(cost, col):
    n = 0
    for sym in re.findall(r'\{([^}]+)\}', cost or ''):
        parts = sym.split('/')
        if col in parts: n += 1
    return n

def mv(cost):
    t = 0
    for sym in re.findall(r'\{([^}]+)\}', cost or ''):
        t += int(sym) if sym.isdigit() else (0 if sym == 'X' else 1)
    return t

# ---------------------------------------------------------------------------------------------------------------
# The opponent term (OpponentAnswerDensity in AnswerValue.h): what each of our answers can hit x how much of it the
# opponent's list holds. Weights: creature 1, planeswalker 1.5, other artifact/enchantment 0.75, a lock/combo piece 4.
# T = min(1, D / 20).
FILTERS = {  # our answer -> the permanent types it can hit
    'Oblivion Ring': {'Creature', 'Artifact', 'Enchantment', 'Planeswalker'},
    'Parallax Wave': {'Creature'},
    'Force of Vigor': {'Artifact', 'Enchantment'},
    'Calming Verse': {'Enchantment'},
}
def opp_terms(cards, opp_list, locks):
    out = {}
    for ans, types in FILTERS.items():
        d = 0.0
        for name, n in opp_list:
            ts = set(cards[name]['types'])
            if 'Land' in ts or not (ts & types): continue
            if name in locks: w = 4.0
            elif 'Creature' in ts and 'Creature' in types: w = 1.0
            elif 'Planeswalker' in ts: w = 1.5
            else: w = 0.75
            d += w * n
        out[ans] = min(1.0, d / 20.0)
    return out

# ---------------------------------------------------------------------------------------------------------------
# The evaluator. `hand` is a list of names; returns (value, per-card utilities in hand order).
LAND_U = [1.0, 1.0, 1.0, 0.75, 0.35]          # land #1..#5, then 0.1
ACCEL_U = [0.9, 0.55]                          # accel #1, #2, then 0.2
COPY_U = {                                     # per-copy base utility, #1, #2, #3+
    "Enchantress's Presence": [0.85, 0.45, 0.2],
    'Sterling Grove':         [0.7, 0.35, 0.15],
    'Opalescence':            [1.0, 0.5, 0.15],
    'Exploration':            [0.25, 0.1, 0.1],
    'Enchanted Evening':      [0.45, 0.1, 0.1],
}
LAND_RANK = ['Temple Garden', 'Windswept Heath', 'Wooded Foothills', 'Forest', 'Plains', 'Sunpetal Grove']  # best first
# The static tie-break ladder (shed FIRST -> LAST) when two cards lose the same value.
TIE = ['Exploration', 'Calming Verse', 'Enchanted Evening', 'Force of Vigor', 'Oblivion Ring', 'Idyllic Tutor',
       'Wild Growth', 'Utopia Sprawl', 'Sterling Grove', "Enchantress's Presence", 'Parallax Wave', 'Opalescence',
       'Sunpetal Grove', 'Plains', 'Forest', 'Wooded Foothills', 'Windswept Heath', 'Temple Garden']

class Eval:
    def __init__(self, cards, opp):
        self.c = cards; self.opp = opp
    def is_land(self, n): return 'Land' in self.c[n]['types']
    def w_land(self, n): return 'W' in self.c[n].get('parameters', {}).get('produces', [])
    def forest_host(self, n):
        p = self.c[n].get('parameters', {})
        return 'Forest' in (self.c[n].get('subtypes') or []) or 'Forest' in p.get('fetch_land_types', [])
    def value(self, hand, on_play=True):
        u = [0.0] * len(hand)
        lands = sorted([i for i, n in enumerate(hand) if self.is_land(hand[i])], key=lambda i: LAND_RANK.index(hand[i]))
        for k, i in enumerate(lands): u[i] = LAND_U[k] if k < len(LAND_U) else 0.1
        L = len(lands)
        host = any(self.forest_host(hand[i]) for i in lands)
        wsrc = sum(1 for i in lands if self.w_land(hand[i]))
        # accel: Sprawl (with a host) before Wild Growth
        acc = [i for i, n in enumerate(hand) if n in ('Utopia Sprawl', 'Wild Growth')]
        acc.sort(key=lambda i: 0 if (hand[i] == 'Utopia Sprawl' and host) else 1)
        for k, i in enumerate(acc):
            base = ACCEL_U[k] if k < len(ACCEL_U) else 0.2
            if hand[i] == 'Utopia Sprawl' and not host: base -= 0.3
            u[i] = base
        A = len(acc)
        if host and any(hand[i] == 'Utopia Sprawl' for i in acc): wsrc += 1
        reach5 = L + A >= 4   # the Evening + Verse bonus needs a realistic route to 5 mana
        cnt = Counter()
        opal = sum(1 for n in hand if n == 'Opalescence'); wave = sum(1 for n in hand if n == 'Parallax Wave')
        ee = any(n == 'Enchanted Evening' for n in hand)
        tut_k = 0
        for i, n in enumerate(hand):
            if self.is_land(n) or n in ('Utopia Sprawl', 'Wild Growth'): continue
            k = cnt[n]; cnt[n] += 1
            if n in COPY_U: x = COPY_U[n][min(k, 2)]
            elif n == 'Parallax Wave': x = [0.85 + 0.25 * self.opp['Parallax Wave'], 0.45, 0.15][min(k, 2)]
            elif n == 'Idyllic Tutor':
                if tut_k == 0: x = 0.85 if (opal > 0) != (wave > 0) else (0.7 if opal == 0 else 0.5)
                else: x = 0.4
                tut_k += 1
            elif n == 'Oblivion Ring': x = (0.3 + 0.6 * self.opp['Oblivion Ring']) * (1.0 if k == 0 else 0.5)
            elif n == 'Force of Vigor': x = (0.25 + 0.6 * self.opp['Force of Vigor']) * (1.0 if k == 0 else 0.5)
            elif n == 'Calming Verse':
                x = (0.15 + 0.6 * self.opp['Calming Verse'] + (0.25 if ee and reach5 else 0.0)) * (1.0 if k == 0 else 0.3)
            else: x = 0.3
            if n == 'Enchanted Evening' and k == 0 and 'Calming Verse' in hand and reach5: x += 0.2
            # colour: white cards
            cost = self.c[n]['mana_cost']; w = pips(cost, 'W')
            if w > 0 and wsrc == 0: x *= 0.5
            elif w >= 2 and wsrc == 1: x *= 0.85
            u[i] = x
        # land shortfall scales every spell (accel too)
        if L < 3:
            a = 1 if A > 0 else 0
            f = {0: 0.05, 1: 0.35 + 0.15 * a + (0.0 if on_play else 0.1), 2: 0.85 + 0.15 * a + (0.0 if on_play else 0.05)}[L]
            f = min(1.0, f)
            for i, n in enumerate(hand):
                if not self.is_land(n): u[i] *= f
        v = sum(u)
        if opal > 0 and wave > 0: v += 0.4 * (1.0 if L >= 2 else 0.5)
        return v, u
    def best_keep(self, hand, k, on_play):
        """Best k-subset of `hand` (the London bottom), ties by the shed ladder."""
        best = None
        for keep in itertools.combinations(range(len(hand)), k):
            sub = [hand[i] for i in keep]
            v = self.value(sub, on_play)[0]
            if best is None or v > best[0] + 1e-9: best = (v, keep)
        return best

MULL_COST = 0.6   # card-disadvantage cost of each mulligan beyond what the evaluator sees (EeHandEval kMullCost)

def mc_W(ev, deck, on_play, n, rng, floor_m=3, cost=None):
    """W[m] = expected value of the position 'about to draw a fresh 7 after m mulligans', in the units of
    v(kept hand) - MULL_COST * m. Keep after m mulligans iff v(hand) - MULL_COST*m >= W[m+1]."""
    cost = MULL_COST if cost is None else cost
    W = {}
    samples = [rng.sample(deck, 7) for _ in range(n)]
    # forced keep at floor_m (4 cards)
    for m in range(floor_m, -1, -1):
        if m == 0: break
        tot = 0.0
        for h in samples:
            v = ev.best_keep(h, 7 - m, on_play)[0] - cost * m
            if m < floor_m: v = max(v, W[m + 1])
            tot += v
        W[m] = tot / n
    return W

def old_keep(cards, hand7, m):
    """EE's current profile rule (AIEngine::KeepHand legacy path): keep at <= 4 cards; 1..5 lands; a spell;
    curve_check two_drop while m < 2 (>= 2 lands and a spell of MV <= 2). The 7 dealt is checked BEFORE bottoming."""
    if 7 - m <= 4: return True
    L = sum(1 for n in hand7 if 'Land' in cards[n]['types'])
    if L < 1 or L > 5 or L == 7: return False
    if m < 2:
        if L < 2: return False
        if not any(mv(cards[n]['mana_cost']) <= 2 for n in hand7 if 'Land' not in cards[n]['types']): return False
    return True

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--cards', default=f'{ROOT}/build/scratch/ctl-integrated/probe_ctlint5/cards.json')
    ap.add_argument('--n', type=int, default=20000)
    ap.add_argument('--mc', type=int, default=4000)
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--examples', type=int, default=6)
    ap.add_argument('--selftest', action='store_true')
    a = ap.parse_args()
    import os
    if not os.path.exists(a.cards): a.cards = f'/workspaces/MagicDeckTester/{a.cards.split(ROOT + "/", 1)[-1]}'
    cards = {x['name']: x for x in json.load(open(a.cards))['cards']}
    ee = [n for n, k in load_cod(EE_DECK) for _ in range(k)]
    assert len(ee) == 60
    opps = {o: opp_terms(cards, load_cod(p), LOCK_PIECES.get(o, set())) for o, p in DECKS.items()}
    if a.selftest:
        hands = [
            ['Idyllic Tutor', 'Opalescence', 'Windswept Heath', 'Plains', 'Temple Garden', 'Plains', 'Parallax Wave'],
            ['Temple Garden', 'Windswept Heath', 'Windswept Heath', 'Plains', 'Wooded Foothills', 'Wild Growth', 'Oblivion Ring'],
        ]
        for o, t in opps.items():
            ev = Eval(cards, t)
            print(o, {k: round(v, 3) for k, v in t.items()})
            for h in hands: print('  ', round(ev.value(h, True)[0], 4), h)
        return
    print('opponent terms T (0..1):')
    for o, t in opps.items(): print(f'  {o:8s}', {k: round(v, 3) for k, v in t.items()})
    for o, t in opps.items():
        ev = Eval(cards, t)
        for on_play in (True, False):
            rng = random.Random(a.seed)
            W = mc_W(ev, ee, on_play, a.mc, rng)
            rng2 = random.Random(a.seed + 7)
            stats = Counter(); ex = {'new_keep_old_mull': [], 'new_mull_old_keep': []}
            for _ in range(a.n):
                h = rng2.sample(ee, 7)
                newk = ev.value(h, on_play)[0] >= W[1]
                oldk = old_keep(cards, h, 0)
                stats[(newk, oldk)] += 1
                key = 'new_keep_old_mull' if newk and not oldk else ('new_mull_old_keep' if oldk and not newk else None)
                if key and len(ex[key]) < a.examples: ex[key].append((round(ev.value(h, on_play)[0], 2), sorted(h)))
            # 6-card decision: fresh 7, bottom 1 by the evaluator (new) vs old rule on the dealt 7
            s6 = Counter()
            for _ in range(a.n):
                h = rng2.sample(ee, 7)
                v6 = ev.best_keep(h, 6, on_play)[0]
                s6[(v6 - MULL_COST >= W[2], old_keep(cards, h, 1))] += 1
            n = a.n
            print(f'\n== EE vs {o}  {"play" if on_play else "draw"}  W1={W[1]:.3f} W2={W[2]:.3f} W3={W[3]:.3f}')
            print(f'  7s: keep new {100*(stats[(True,True)]+stats[(True,False)])/n:.1f}%  old {100*(stats[(True,True)]+stats[(False,True)])/n:.1f}%'
                  f'  disagree {100*(stats[(True,False)]+stats[(False,True)])/n:.1f}% (new keep/old mull {100*stats[(True,False)]/n:.1f}%, new mull/old keep {100*stats[(False,True)]/n:.1f}%)')
            print(f'  6s: keep new {100*(s6[(True,True)]+s6[(True,False)])/n:.1f}%  old {100*(s6[(True,True)]+s6[(False,True)])/n:.1f}%'
                  f'  disagree {100*(s6[(True,False)]+s6[(False,True)])/n:.1f}%')
            for k, v in ex.items():
                print(f'  {k}:')
                for e in v: print('    ', e)

if __name__ == '__main__':
    main()
