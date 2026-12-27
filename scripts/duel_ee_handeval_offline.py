#!/usr/bin/env python3
"""Offline mirror of Enchanted Evening's duel BUCKET hand policy (src/ai/duel/EeHandEval.h).

docs/design/duel-keep-policy-proposal.md. ONE bucket assignment (the EE bucket design,
docs/design/enchanted-evening-discard-buckets.md, plus the duel INTERACTION bucket) drives:
  * the shed order (cleanup discard, and the London bottom = the shed applied to the dealt 7): each hand card gets the
    PRIORITY of the slot it fills (quota-first, net of board); shed lowest priority first, recomputed per removal;
  * the keep (a STOPGAP until the learned duel keep model): the hand's FILL = sum over its cards of the slot's fill
    VALUE x quality (castable by the horizon turn; a tutor / Presence stand-in counts at a discount), averaged over the
    draws to the horizon turn (play/draw aware). Keep iff fill(kept hand) >= W[m+1] = the expected fill of mulliganing
    again (Monte Carlo over fresh 7s, the same shed choosing the bottom, recursively, forced keep at 4 cards).
It must stay in step with EeHandEval.cpp: test/unit/test_duel_ee_handeval.cpp pins fixed hands; --selftest prints them.

Usage: python3 scripts/duel_ee_handeval_offline.py [--cards CARDS.json] [--n 20000] [--seed 1] [--selftest]
"""
import argparse, json, os, random, re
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
    return sum(1 for sym in re.findall(r'\{([^}]+)\}', cost or '') if col in sym.split('/'))

def mv(cost):
    t = 0
    for sym in re.findall(r'\{([^}]+)\}', cost or ''):
        t += int(sym) if sym.isdigit() else (0 if sym == 'X' else 1)
    return t

# ---------------------------------------------------------------------------------------------------------------
# The GENERAL opponent term (EeHandEval.h AnswerDensity): what an answer can hit x how much of it the opponent's list
# holds. Weights: creature 1, planeswalker 1.5, other artifact/enchantment 0.75, a lock/combo piece 4. T = min(1, D/20).
FILTERS = {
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
# THE BUCKETS AND THEIR MARGINAL-VALUE CURVES (PENDING USER REVIEW). Every card is assigned to a slot of a bucket
# (quota-first, net of board); its value is the slot's place on that bucket's curve. USER 2026-12-26: "there are
# diminishing returns as you add more in any one bucket. Certain cards would drop off quickly like combo pieces where
# duplicates are not all that important (although they are redundancy in 1v1), but for lands it would be more gradual.
# Other cards that don't fit in our buckets are useful, but score lower."
EE, OPAL, WAVE = 'Enchanted Evening', 'Opalescence', 'Parallax Wave'
PRES = "Enchantress's Presence"
LOCK = [EE, OPAL, WAVE]                        # tutor / Presence fill order (USER ruling 16)
LOCK_CURVE = {EE: [1.0, 0.2, 0.05], OPAL: [1.0, 0.3, 0.05], WAVE: [1.0, 0.2, 0.05]}   # copy #1, #2, #3+
MANA_QUOTA, WHITE_QUOTA, LAND_FLOOR = 5, 2, 3
MANA_CURVE = [1.0, 1.0, 0.85, 0.5, 0.3]        # mana source #1..#5 (lands and mana Auras, hand + battlefield)
MANA_OVER, AURA_OVER_PRES = 0.1, 0.15          # beyond the quota (an Aura draws off a Presence)
K_TUTOR, K_PRES = 0.75, 0.5                    # a stand-in for an empty slot: tutor, Enchantress's Presence
DRAW_V, PRES2_V = 0.35, 0.15                   # Presence filling no slot; a 2nd Presence
# INTERACTION: value = class BASE x opponent FACTOR, FACTOR = clamp(T / T_REF, lo, hi) per class (T = the card-data
# opponent term; T_REF = an average opponent). USER 2026-12-26: "removal is easy to distinguish where it is good and
# bad, but counterspells and discard are almost generically useful." So removal (creature / any-permanent / artifact-
# enchantment hate) scales strongly; counter / discard (the general shape; EE has none) barely move.
INT_BASE = {'removal': 0.4, 'type_hate': 0.4, 'counter': 0.4, 'discard': 0.35}
INT_CLAMP = {'removal': (0.1, 2.0), 'type_hate': (0.1, 2.0), 'counter': (0.8, 1.2), 'discard': (0.8, 1.2)}
INT_CLASS = {'Oblivion Ring': 'removal', WAVE: 'removal', 'Force of Vigor': 'type_hate', 'Calming Verse': 'type_hate'}
T_REF = 0.5
def int_value(name, t):
    c = INT_CLASS[name]; lo, hi = INT_CLAMP[c]
    return INT_BASE[c] * min(hi, max(lo, t / T_REF))
INT_CURVE = [1.0, 0.6, 0.25]                    # 1st, 2nd, 3rd+ interaction card (best first)
TYPE_HATE_DUP = 0.25                            # a 2nd Verse / FoV (11-26: "I would only keep 1 of Calming Verse or Force of Vigor")
EXPL_LANDS_V, EXPL_V = 0.4, 0.1                # Exploration with 3+ kept lands / otherwise
BEAT_GROVE_V = 0.2                             # a spare Grove while Evening is not ours and Opalescence is
OFF_V = 0.15                                   # a card no bucket wants (a tutor with no slot to fill)
HORIZON_TURN = 4                               # the opening: turns 1..4 (3 draws on the play, 4 on the draw)
TIE = ['Idyllic Tutor', 'Exploration', 'Force of Vigor', 'Calming Verse', 'Oblivion Ring', 'Enchanted Evening',
       'Sterling Grove', 'Wild Growth', 'Utopia Sprawl', PRES, 'Parallax Wave', 'Opalescence',
       'Sunpetal Grove', 'Plains', 'Forest', 'Wooded Foothills', 'Windswept Heath', 'Temple Garden']
AURAS = ('Utopia Sprawl', 'Wild Growth')

class Model:
    def __init__(self, cards, terms):
        self.c = cards; self.t = terms; self.f = {}
    def feat(self, n):
        f = self.f.get(n)
        if f is None:
            c = self.c[n]; p = c.get('parameters', {}); prod = p.get('produces') or []
            land = 'Land' in c['types']
            f = dict(name=n, land=land, wland=land and 'W' in prod, gland=land and 'G' in prod,
                     host=land and ('Forest' in (c.get('subtypes') or []) or 'Forest' in (p.get('fetch_land_types') or [])),
                     mv=mv(c['mana_cost']), w=min(2, pips(c['mana_cost'], 'W')), g=pips(c['mana_cost'], 'G'),
                     green='{G' in (c['mana_cost'] or ''), tie=TIE.index(n) if n in TIE else -1)
            self.f[n] = f
        return f

    def assign(self, hand, board=()):
        """Per hand card (value, kind) with kind in real / tutor / pres; board cards fill slots and get nothing."""
        F = [self.feat(x) for x in hand]; B = [self.feat(x) for x in board]
        n = len(hand)
        val = [OFF_V] * n; kind = ['real'] * n; done = [False] * n
        bnames = [b['name'] for b in B]
        if EE in bnames and OPAL in bnames:
            return self.assign_locked(F)
        def held(x): return x in bnames or x in hand
        # LOCK: copy #1 fills the slot (board first); duplicates drop down the curve
        lock_filled = {x: x in bnames for x in LOCK}
        copies = Counter(b for b in bnames if b in LOCK)
        spare_wave = []
        for i in range(n):
            x = F[i]['name']
            if x not in LOCK: continue
            k = copies[x]; copies[x] += 1
            val[i] = LOCK_CURVE[x][min(k, 2)]; done[i] = True
            if k == 0: lock_filled[x] = True
            elif x == WAVE: spare_wave.append(i)
        # MANA: board mana first, then hand mana by preference (white sources while white < 2, a Forest host, lands up
        # to the land floor, then the usable Auras, then the other lands), down the curve; beyond the quota: overflow.
        bl = [b for b in B if b['land']]
        b_aura = [b for b in B if b['name'] in AURAS]
        filled = len(bl) + len(b_aura)
        st = dict(w=sum(1 for b in bl if b['wland']) + sum(1 for b in b_aura if b['name'] == 'Utopia Sprawl'),
                  host=any(b['host'] for b in bl))
        lands_kept = len(bl)
        pool = [i for i in range(n) if F[i]['land']]
        ha = [i for i in range(n) if F[i]['name'] in AURAS]
        pres_held = held(PRES)
        def land_key(i):
            f = F[i]
            return (-(4 if (f['wland'] and st['w'] < WHITE_QUOTA) else 0) - (2 if (f['host'] and not st['host']) else 0)
                    - (1 if f['wland'] and f['gland'] else 0), -f['tie'])
        def take(i):
            order.append(i); st['w'] += 1 if F[i]['wland'] else 0; st['host'] |= F[i]['host']
        order = []
        while pool and len(bl) + len(order) < LAND_FLOOR:
            pool.sort(key=land_key); take(pool.pop(0))
        any_land = bool(bl) or bool(order) or bool(pool)
        host_any = st['host'] or any(F[i]['host'] for i in pool)
        usable = [i for i in ha if any_land and (F[i]['name'] == 'Wild Growth' or host_any)]
        usable.sort(key=lambda i: (0 if F[i]['name'] == 'Utopia Sprawl' else 1))
        order += usable
        while pool:
            pool.sort(key=land_key); take(pool.pop(0))
        order += [i for i in ha if i not in usable]
        for i in order:
            if filled < MANA_QUOTA:
                val[i] = MANA_CURVE[filled]; filled += 1
                lands_kept += 1 if F[i]['land'] else 0
            elif F[i]['land']: val[i] = MANA_OVER
            else: val[i] = AURA_OVER_PRES if pres_held else MANA_OVER
            done[i] = True
        # TUTORS stand in for empty slots: a Grove on the battlefield first, then Idyllic Tutor, then a Grove in hand;
        # LOCK slots (Evening, Opalescence, Wave), then one mana Aura while mana is short, then Presence.
        tut = [None] * sum(1 for b in bnames if b == 'Sterling Grove')
        tut += [i for i in range(n) if F[i]['name'] == 'Idyllic Tutor']
        tut += [i for i in range(n) if F[i]['name'] == 'Sterling Grove']
        k = 0
        def stand(i, v):
            if i is not None: val[i], kind[i], done[i] = max(v * K_TUTOR, OFF_V), 'tutor', True
        for x in LOCK:
            if not lock_filled[x] and k < len(tut):
                stand(tut[k], LOCK_CURVE[x][0]); lock_filled[x] = True; k += 1
        if filled < MANA_QUOTA and k < len(tut):
            stand(tut[k], MANA_CURVE[filled]); filled += 1; k += 1
        if not pres_held and k < len(tut):
            stand(tut[k], DRAW_V); k += 1
        beat_grove = (not held(EE)) and held(OPAL)
        for i in tut[k:]:
            if i is None: continue
            if F[i]['name'] == 'Sterling Grove' and beat_grove: val[i] = BEAT_GROVE_V; beat_grove = False
            else: val[i] = OFF_V
            done[i] = True
        # PRESENCE: one fills one empty slot (LOCK, then MANA) or is the card engine; more copies are overflow
        first = PRES not in bnames
        for i in range(n):
            if F[i]['name'] != PRES: continue
            done[i] = True
            if not first: val[i] = PRES2_V; continue
            first = False
            empty = [x for x in LOCK if not lock_filled[x]]
            if empty:
                lock_filled[empty[0]] = True; val[i], kind[i] = max(LOCK_CURVE[empty[0]][0] * K_PRES, DRAW_V), 'pres'
            elif filled < MANA_QUOTA and MANA_CURVE[filled] * K_PRES > DRAW_V:
                val[i], kind[i] = MANA_CURVE[filled] * K_PRES, 'pres'; filled += 1
            else: val[i] = DRAW_V
        # EXPLORATION: worth keeping only when land-heavy (3+ kept lands)
        for i in range(n):
            if F[i]['name'] == 'Exploration':
                val[i] = EXPL_LANDS_V if lands_kept >= 3 else EXPL_V; done[i] = True
        # INTERACTION (duel): one bucket, best card first down INT_CURVE; each card's value is its class base x the
        # opponent factor. A 2nd type-hate card (Verse / FoV) takes TYPE_HATE_DUP (11-26: keep only one). A spare
        # Parallax Wave is removal here, never below its lock-duplicate value.
        tv = self.t['Calming Verse']
        if held(EE) and filled >= 4: tv = 1.0         # under Evening, Verse destroys every opposing permanent
        tt = {'Calming Verse': tv, 'Force of Vigor': self.t['Force of Vigor'], 'Oblivion Ring': self.t['Oblivion Ring'],
              WAVE: self.t['Parallax Wave']}
        cand = [i for i in range(n) if F[i]['name'] in INT_CLASS and (not done[i] or i in spare_wave)]
        cand.sort(key=lambda i: (-int_value(F[i]['name'], tt[F[i]['name']]), F[i]['tie']))
        # a 2nd+ type-hate card takes TYPE_HATE_DUP and does not use up a place on the curve (keeps the shed monotone)
        th_seen = False; ranked = []; dups = []
        for i in cand:
            if INT_CLASS[F[i]['name']] == 'type_hate':
                if th_seen: dups.append(i); continue
                th_seen = True
            ranked.append(i)
        for j, i in enumerate(ranked):
            nm = F[i]['name']; v = int_value(nm, tt[nm]) * INT_CURVE[min(j, 2)]
            val[i] = max(val[i], v) if i in spare_wave else v
            done[i] = True
        for i in dups:
            nm = F[i]['name']; val[i] = int_value(nm, tt[nm]) * TYPE_HATE_DUP; done[i] = True
        return list(zip(val, kind))

    def assign_locked(self, F):
        """LOCKED (Evening + Opalescence ours): lands first, then non-green dead cards, then green cards beyond the pitch
        need, then spare Force of Vigor; one Force of Vigor plus its pitch card last. Values are ranks (shed only)."""
        n = len(F); out = [(1.0, 'real')] * n
        fov = [i for i in range(n) if F[i]['name'] == 'Force of Vigor']
        green = [i for i in range(n) if not F[i]['land'] and F[i]['green'] and F[i]['name'] != 'Force of Vigor']
        for i in range(n):
            if F[i]['land']: out[i] = (0.0, 'real')
        for i in green: out[i] = (2.0, 'real')
        if fov:
            out[fov[0]] = (5.0, 'real')
            if len(fov) > 1: out[fov[1]] = (4.0, 'real')
            elif green: out[green[0]] = (4.0, 'real')
            for i in fov[2:]: out[i] = (3.0, 'real')
        return out

    def static_value(self, hand, board=()):
        return sum(v for v, _ in self.assign(hand, board))

    def shed_order(self, hand, board=()):
        """Most expendable first: repeatedly remove the card whose removal costs the least value (ties: the TIE list)."""
        live = list(range(len(hand))); out = []
        while live:
            cur = [hand[i] for i in live]
            v0 = self.static_value(cur, board)
            best = None
            for q in range(len(live)):
                loss = v0 - self.static_value(cur[:q] + cur[q + 1:], board)
                key = (round(loss, 9), self.feat(hand[live[q]])['tie'])
                if best is None or key < best[0]: best = (key, q)
            out.append(live.pop(best[1]))
        return out

    def bottom(self, hand, k):
        """The London bottom: the shed applied to the dealt hand; returns the kept cards."""
        if k <= 0: return list(hand)
        drop = set(self.shed_order(hand)[:k])
        return [hand[i] for i in range(len(hand)) if i not in drop]

    # ---- the fill (keep) ----
    def fill(self, cards, turn=HORIZON_TURN):
        """(fill, usable) of the cards seen by the end of `turn`: a land counts at its slot value; a spell counts when
        castable on that turn (mana = min(lands, turn) + the mana Auras cast on earlier turns)."""
        a = self.assign(cards)
        F = [self.feat(x) for x in cards]
        L = sum(1 for f in F if f['land'])
        host = any(f['host'] for f in F)
        gsrc = sum(1 for f in F if f['gland'])
        A = sum(1 for f in F if (f['name'] == 'Wild Growth' and L > 0 and gsrc > 0) or (f['name'] == 'Utopia Sprawl' and host))
        mana = min(L, turn) + min(A, max(0, turn - 1))
        wl = sum(1 for f in F if f['wland'])
        # an Aura names / copies W: Utopia Sprawl on a Forest host (chosen colour), Wild Growth on a white land
        wsrc = wl + (1 if host and 'Utopia Sprawl' in cards else 0) + (1 if wl > 0 and 'Wild Growth' in cards else 0)
        greens = sum(1 for f in F if not f['land'] and f['green'])
        tot = 0.0; usable = 0
        for i, f in enumerate(F):
            v, k = a[i]
            if f['land']: ok = True
            elif f['name'] == 'Utopia Sprawl': ok = host
            elif f['name'] == 'Wild Growth': ok = L > 0 and gsrc > 0
            else:
                ok = f['mv'] <= mana and wsrc >= f['w'] and (f['g'] == 0 or gsrc >= 1)
                if f['name'] == 'Force of Vigor' and not ok: ok = greens >= 2   # pitch another green card
            if ok:
                tot += v
                usable += 1 if v > MANA_OVER + 1e-9 else 0   # overflow (beyond every quota) carries no residual
        return tot, usable

    def fill_T(self, hand, library, on_play, rng, S):
        """Over S draw samples: (mean opening fill = the fill of every opening turn 1..HORIZON_TURN averaged (tempo),
        mean fill at the horizon turn, mean usable cards at the horizon turn)."""
        d = HORIZON_TURN - 1 if on_play else HORIZON_TURN
        tot = 0.0; hz = 0.0; us = 0.0
        for _ in range(S):
            dr = rng.sample(library, d)
            for t in range(1, HORIZON_TURN + 1):
                f, u = self.fill(list(hand) + dr[:t - 1 if on_play else t], t)
                tot += f / HORIZON_TURN
            hz += f; us += u
        return tot / S, hz / S, us / S

    def value_T(self, hand, library, on_play, rng, S, r):
        """The keep value: opening fill + r per card usable at the horizon (r = the deck's mean horizon fill per usable
        card: what a card in play-able shape is worth beyond the horizon)."""
        f, _, u = self.fill_T(hand, library, on_play, rng, S)
        return f + r * u

def minus(deck, hand):
    lib = list(deck)
    for n in hand: lib.remove(n)
    return lib

def mc_W(m_, deck, on_play, n, rng, S, floor_m=3):
    """W[m] = expected VALUE of 'about to draw a fresh 7 after m mulligans'; W['r'] = the per-card residual (the mean
    horizon fill per card seen of a fresh 7: what a card is worth beyond the horizon). value(hand) = fill_T + r*|hand|."""
    W = {}
    samples = [rng.sample(deck, 7) for _ in range(n)]
    fs = [m_.fill_T(h, minus(deck, h), on_play, rng, S) for h in samples]
    r = sum(x[1] for x in fs) / sum(x[2] for x in fs)
    W['r'] = r
    for m in range(floor_m, 0, -1):
        tot = 0.0
        for h in samples:
            v = m_.value_T(m_.bottom(h, m), minus(deck, h), on_play, rng, S, r)
            if m < floor_m: v = max(v, W[m + 1])
            tot += v
        W[m] = tot / n
    return W

def old_keep(cards, hand7, m):
    """EE's profile rule (AIEngine::KeepHand legacy path): keep at <= 4 cards; 1..5 lands; a spell; curve_check
    two_drop while m < 2 (>= 2 lands and a spell of MV <= 2). The 7 dealt is checked BEFORE bottoming."""
    if 7 - m <= 4: return True
    L = sum(1 for n in hand7 if 'Land' in cards[n]['types'])
    if L < 1 or L > 5 or L == 7: return False
    if m < 2:
        if L < 2: return False
        if not any(mv(cards[n]['mana_cost']) <= 2 for n in hand7 if 'Land' not in cards[n]['types']): return False
    return True

SELFTEST = [
    ['Idyllic Tutor', 'Opalescence', 'Windswept Heath', 'Plains', 'Temple Garden', 'Plains', 'Parallax Wave'],
    ['Opalescence', 'Opalescence', 'Opalescence', 'Wild Growth', 'Temple Garden', 'Sunpetal Grove', 'Forest'],
    ['Windswept Heath', 'Calming Verse', 'Wooded Foothills', 'Sterling Grove', 'Enchanted Evening', 'Force of Vigor', 'Parallax Wave'],
    ['Calming Verse', 'Exploration', 'Forest', 'Temple Garden', 'Windswept Heath', 'Opalescence', 'Utopia Sprawl'],
    ['Calming Verse', "Enchantress's Presence", 'Force of Vigor', 'Force of Vigor', 'Forest', 'Oblivion Ring', 'Temple Garden'],
    ['Forest', 'Plains', 'Temple Garden', 'Windswept Heath', 'Wooded Foothills', 'Sunpetal Grove', 'Opalescence', 'Parallax Wave'],
]

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--cards', default=f'{ROOT}/build/scratch/ctl-integrated/probe_ctlint5/cards.json')
    ap.add_argument('--n', type=int, default=20000)
    ap.add_argument('--mc', type=int, default=4000)
    ap.add_argument('--S', type=int, default=8, help='horizon draw samples per hand')
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--examples', type=int, default=5)
    ap.add_argument('--opps', default=','.join(DECKS))
    ap.add_argument('--selftest', action='store_true')
    a = ap.parse_args()
    if not os.path.exists(a.cards): a.cards = f'/workspaces/MagicDeckTester/{a.cards.split(ROOT + "/", 1)[-1]}'
    cards = {x['name']: x for x in json.load(open(a.cards))['cards']}
    ee = [n for n, k in load_cod(EE_DECK) for _ in range(k)]
    assert len(ee) == 60
    opps = {o: opp_terms(cards, load_cod(DECKS[o]), LOCK_PIECES.get(o, set())) for o in a.opps.split(',')}
    if a.selftest:
        for o, t in opps.items():
            m_ = Model(cards, t)
            print(o, {k: round(v, 3) for k, v in t.items()})
            for h in SELFTEST:
                asg = m_.assign(h)
                print('   static=%.3f fill(T, no draws)=%.3f usable %d' % ((m_.static_value(h),) + m_.fill(h)),
                      [h[i] for i in m_.shed_order(h)])
                print('      ', [(n, round(v, 3), k) for n, (v, k) in zip(h, asg)])
        return
    print('opponent terms T (0..1):')
    for o, t in opps.items(): print(f'  {o:8s}', {k: round(v, 3) for k, v in t.items()})
    for o, t in opps.items():
        m_ = Model(cards, t)
        for on_play in (True, False):
            rng = random.Random(a.seed)
            W = mc_W(m_, ee, on_play, a.mc, rng, a.S)
            rng2 = random.Random(a.seed + 7); rng3 = random.Random(a.seed + 11)
            stats = Counter(); ex = {'new_keep_old_mull': [], 'new_mull_old_keep': []}
            for _ in range(a.n):
                h = rng2.sample(ee, 7)
                v = m_.value_T(h, minus(ee, h), on_play, rng3, a.S, W['r'])
                newk = v >= W[1]; oldk = old_keep(cards, h, 0)
                stats[(newk, oldk)] += 1
                key = 'new_keep_old_mull' if newk and not oldk else ('new_mull_old_keep' if oldk and not newk else None)
                if key and len(ex[key]) < a.examples: ex[key].append((round(v, 2), sorted(h)))
            s6 = Counter()
            for _ in range(a.n):
                h = rng2.sample(ee, 7)
                v6 = m_.value_T(m_.bottom(h, 1), minus(ee, h), on_play, rng3, a.S, W['r'])
                s6[(v6 >= W[2], old_keep(cards, h, 1))] += 1
            n = a.n
            print(f'\n== EE vs {o}  {"play" if on_play else "draw"}  W1={W[1]:.3f} W2={W[2]:.3f} W3={W[3]:.3f} r={W["r"]:.3f}')
            print(f'  7s: keep new {100*(stats[(True,True)]+stats[(True,False)])/n:.1f}%  old {100*(stats[(True,True)]+stats[(False,True)])/n:.1f}%'
                  f'  disagree {100*(stats[(True,False)]+stats[(False,True)])/n:.1f}% (new keep/old mull {100*stats[(True,False)]/n:.1f}%, new mull/old keep {100*stats[(False,True)]/n:.1f}%)')
            print(f'  6s: keep new {100*(s6[(True,True)]+s6[(True,False)])/n:.1f}%  old {100*(s6[(True,True)]+s6[(False,True)])/n:.1f}%'
                  f'  disagree {100*(s6[(True,False)]+s6[(False,True)])/n:.1f}%')
            for k, v in ex.items():
                print(f'  {k}:')
                for e in v: print('    ', e)

if __name__ == '__main__':
    main()
