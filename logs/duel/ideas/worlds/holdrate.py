#!/usr/bin/env python3
"""Behavioural-evidence calibration from duel replay traces (read-only; idea-worlds, docs/design/duel-idea-worlds.md).

For every own turn of a side in the non-AB games of the given trace dirs, it measures, per deck:
  * r_hold: P(a sorcery-speed nonland card X is STILL in hand at end of turn with >= cmc(X) mana left unspent
            | X was in hand after the draw and cmc(X) <= the side's mana sources at end of turn).
    This is the likelihood factor for "ended the turn with u unspent mana" on a sampled hand that holds X
    (the alternative, a hand without a castable X, ends with u unspent with probability ~1).
  * pass_instant: P(hand holds an instant / flash card | the side cast NOTHING in its turn with >= 2 mana up)
    against the same rate over all its turns (evidence strength of "passed with mana up").
  * vial: Merfolk with Aether Vial at N (counters approximated as own upkeeps since it entered), end of the
    OPPONENT's turn: P(an N-cmc creature still in hand | one was in hand at the opponent's turn start).
Approximations (stated in the doc): mana = untapped lands + untapped non-new mana creatures + Sol Ring 2 +
land auras on untapped lands; colours ignored; Vial counters assume one per upkeep.
Usage: python3 holdrate.py <cards.json> <trace_dir> [<trace_dir> ...]
"""
import collections, glob, json, os, re, sys

cards = json.load(open(sys.argv[1]))['cards']
info = {}
for c in (cards.values() if isinstance(cards, dict) else cards):
    mc = c.get('mana_cost') or ''
    cmc = 0
    for sym in re.findall(r'\{([^}]*)\}', mc):
        if sym.isdigit(): cmc += int(sym)
        elif sym.upper() == 'X': pass
        else: cmc += 1
    t = c.get('types') or []
    kw = c.get('keywords') or []
    flash = 'Flash' in kw or (c.get('oracle_text') or '').startswith('Flash')
    info[c['name']] = dict(cmc=cmc, land='Land' in t, instant=('Instant' in t) or flash, creature='Creature' in t,
                           types=t)
MANA_CRE = {'Llanowar Elves': 1, 'Fyndhorn Elves': 1, 'Elvish Mystic': 1, 'Elvish Archdruid': 1, 'Priest of Titania': 1}

def deck_of(job, side):
    parts = job.split('__')
    return parts[1] if side == 'A' else parts[2]

def mana(bf):
    m = 0
    for p in bf:
        if p.get('tapped'): continue
        n = p['cardName']
        if p.get('isLand'):
            m += 1
        elif n in MANA_CRE and not p.get('new'):
            m += MANA_CRE[n]
        elif n == 'Sol Ring':
            m += 2
    untapped = {p['card'] for p in bf if p.get('isLand') and not p.get('tapped')}
    for p in bf:
        if p['cardName'] in ('Utopia Sprawl', 'Wild Growth') and p.get('attachedTo') in untapped: m += 1
    return m

def sources(bf):
    m = 0
    for p in bf:
        n = p['cardName']
        if p.get('isLand'): m += 1
        elif n in MANA_CRE and not p.get('new'): m += 1
        elif n == 'Sol Ring': m += 2
        elif n in ('Utopia Sprawl', 'Wild Growth'): m += 1
    return m

S = collections.defaultdict(lambda: collections.Counter())
for td in sys.argv[2:]:
    for f in sorted(glob.glob(os.path.join(td, '*_duel.json'))):
        job = os.path.basename(f).split('_gi')[0]
        if job.startswith('AB__') or job.count('__') < 3: continue
        try: d = json.load(open(f))
        except Exception: continue
        steps = d.get('steps', [])
        # group by (round, active)
        turns = collections.OrderedDict()
        for s in steps:
            a = s.get('active')
            if a in ('A', 'B'): turns.setdefault((s.get('round'), a), []).append(s)
        vial_since = {}
        for (rnd, a), ss in turns.items():
            deck = deck_of(job, a)
            st = S[deck]
            draw = next((s for s in ss if s['kind'] == 'DRAW' and s.get('actor') == a), ss[0])
            end = next((s for s in ss if s['kind'] == 'END_TURN'), None)
            if end is None: continue
            h0 = [c['cardName'] for c in draw['boards'][a]['hand']]
            h1 = [c['cardName'] for c in end['boards'][a]['hand']]
            bf = end['boards'][a]['battlefield']
            u, src = mana(bf), sources(bf)
            cast = any(s['kind'] == 'CAST_SPELL' and s.get('actor') == a for s in ss)
            st['turns'] += 1
            h1c = collections.Counter(h1)
            for n in set(h0):
                i = info.get(n)
                if not i or i['land'] or i['instant']: continue
                k = min(h0.count(n), h1c.get(n, 0))
                cls = 'creature' if i['creature'] else ('/'.join(x for x in i['types'] if x != 'Legendary') or '?')
                if i['cmc'] <= src:
                    st['B'] += 1; st['B:' + cls] += 1
                    if k > 0 and i['cmc'] <= u:
                        st['A'] += 1; st['A:' + cls] += 1
            has_inst = any(info.get(n, {}).get('instant') and not info.get(n, {}).get('land') for n in h1)
            st['inst_all'] += has_inst
            if not cast and u >= 2:
                st['pass_up'] += 1; st['inst_pass_up'] += has_inst
            # Vial: the OTHER side's turn (a != Merfolk side); Merfolk's vial counters approximated
            o = 'B' if a == 'A' else 'A'
            if deck_of(job, o) == 'Merfolk':
                obf = end['boards'][o]['battlefield']
                vials = [p for p in obf if p['cardName'] == 'Aether Vial']
                if vials:
                    key = vials[0]['card']
                    n_up = vial_since.get(key, 0)
                    if n_up > 0:
                        oh0 = [c['cardName'] for c in ss[0]['boards'][o]['hand']]
                        oh1 = [c['cardName'] for c in end['boards'][o]['hand']]
                        had = [n for n in oh0 if info.get(n, {}).get('creature') and info[n]['cmc'] == n_up]
                        if had and not vials[0].get('tapped'):
                            S['Merfolk']['vial_B'] += 1
                            if any(n in oh1 for n in had): S['Merfolk']['vial_A'] += 1
            if deck == 'Merfolk':
                for p in bf:
                    if p['cardName'] == 'Aether Vial':
                        vial_since[p['card']] = vial_since[p['card']] + 1 if p['card'] in vial_since else 0
        # (Vial counters: first own turn with the Vial on board = 0 counters; +1 per later own turn)

for deck in sorted(S):
    st = S[deck]
    r = st['A'] / st['B'] if st['B'] else float('nan')
    line = f"{deck:22s} turns={st['turns']:4d} r_hold={st['A']}/{st['B']}={r:.2f}"
    for k in sorted(k for k in st if k.startswith('B:')):
        c = k[2:]
        line += f" | {c} {st['A:'+c]}/{st[k]}"
    pu = st['pass_up']
    line += f" || inst|all={st['inst_all']}/{st['turns']}={st['inst_all']/max(1,st['turns']):.2f} inst|pass_up={st['inst_pass_up']}/{pu}={st['inst_pass_up']/max(1,pu):.2f}"
    if st['vial_B']: line += f" || vial_held={st['vial_A']}/{st['vial_B']}"
    print(line)
