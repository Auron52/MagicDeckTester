#!/usr/bin/env python3
"""How many UNIFORM sampled opponent hands contradict "ended its own turn with u mana unspent" (idea-worlds).

At every END_TURN of a side with u >= 1 unspent mana (holdrate.py's mana model) and h >= 1 cards in hand, it draws
400 uniform hands of size h from that side's unseen pool (decklist minus its public cards: battlefield, graveyard, exile)
and reports the share holding >= 1 sorcery-speed nonland card with cmc <= u ("implausible": the policy holds such a card
with probability r_hold ~ 0.02-0.18, holdrate.py), against the same indicator on the REAL hand.
Usage: python3 implausible.py <cards.json> <decks_dir> <trace_dir> [...]
"""
import collections, glob, json, os, random, re, sys
sys.path.insert(0, os.path.dirname(__file__))
cards = json.load(open(sys.argv[1]))['cards']
info = {}
for c in (cards.values() if isinstance(cards, dict) else cards):
    cmc = 0
    for sym in re.findall(r'\{([^}]*)\}', c.get('mana_cost') or ''):
        cmc += int(sym) if sym.isdigit() else (0 if sym.upper() == 'X' else 1)
    t = c.get('types') or []
    flash = 'Flash' in (c.get('keywords') or []) or (c.get('oracle_text') or '').startswith('Flash')
    info[c['name']] = dict(cmc=cmc, land='Land' in t, instant=('Instant' in t) or flash)
DECKS = {'EE': 'Enchanted Evening', 'Stompy': 'Stompy Surprise', 'Merfolk': 'Merfolk', 'Cyclone': 'Unpredictable Cyclone',
         'MBurn': 'Midrange Burn'}
lists = {}
for k, v in DECKS.items():
    txt = open(os.path.join(sys.argv[2], v, v + '.cod')).read()
    l = []
    for n, name in re.findall(r'number="(\d+)" name="([^"]*)"', txt): l += [name] * int(n)
    lists[k] = l
MANA_CRE = {'Llanowar Elves', 'Fyndhorn Elves', 'Elvish Mystic', 'Elvish Archdruid', 'Priest of Titania'}
def mana(bf):
    m = 0
    untapped = {p['card'] for p in bf if p.get('isLand') and not p.get('tapped')}
    for p in bf:
        if p.get('tapped'): continue
        n = p['cardName']
        if p.get('isLand'): m += 1
        elif n in MANA_CRE and not p.get('new'): m += 1
        elif n == 'Sol Ring': m += 2
    for p in bf:
        if p['cardName'] in ('Utopia Sprawl', 'Wild Growth') and p.get('attachedTo') in untapped: m += 1
    return m
def castable(n, u):
    i = info.get(n)
    return bool(i) and not i['land'] and not i['instant'] and i['cmc'] <= u
rng = random.Random(1)
S = collections.defaultdict(collections.Counter)
for td in sys.argv[3:]:
    for f in sorted(glob.glob(os.path.join(td, '*_duel.json'))):
        job = os.path.basename(f).split('_gi')[0]
        if job.startswith('AB__') or job.count('__') < 3: continue
        parts = job.split('__')
        try: d = json.load(open(f))
        except Exception: continue
        for s in d.get('steps', []):
            if s['kind'] != 'END_TURN': continue
            a = s['active']; deck = parts[1] if a == 'A' else parts[2]
            b = s['boards'][a]
            hand = [c['cardName'] for c in b['hand']]
            u = mana(b['battlefield'])
            if u < 1 or not hand or deck not in lists: continue
            pool = list(lists[deck])
            for z in (b['battlefield'], b['graveyard'], b['exile']):
                for c in z:
                    if c['cardName'] in pool: pool.remove(c['cardName'])
            h = len(hand)
            if h > len(pool): continue
            hits = sum(any(castable(n, u) for n in rng.sample(pool, h)) for _ in range(400))
            st = S[deck]
            st['ev'] += 1
            st['uni'] += hits / 400.0
            st['real'] += any(castable(n, u) for n in hand)
for deck in sorted(S):
    st = S[deck]
    print(f"{deck:8s} end-of-turn states with u>=1: {st['ev']:4d}  uniform hands 'implausible': {st['uni']/st['ev']:.2f}"
          f"  real hands: {st['real']/st['ev']:.2f}")
