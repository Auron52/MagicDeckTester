#!/usr/bin/env python3
"""DESIGN SKETCH (doc only, no engine wiring): the opponent FACTOR of counterspells and targeted discard.

docs/design/duel-keep-policy-proposal.md section 3b. Enchanted Evening has neither card type; this prints the sanity
table of the proposed model for the 20 duel-only control decks to use later. Card facts come from cards.json params
(mana cost, damage, discard restrictions, life loss); the opponent's KEY pieces (its one-item buckets) are listed here
from the decks' bucket policies / duel classes (a real implementation reads the opponent provider's buckets).

Usage: python3 scripts/duel_control_factor_sketch.py
"""
import json, os, re, subprocess

ROOT = __file__.rsplit('/scripts/', 1)[0]
SHARED = 'origin/phase-1-2-deck-analyzer'

# Opponent -> (deck path, key pieces = one-item buckets the plan relies on). Empty = a redundant (threat-pool) deck.
DECKS = {
    'Fluctuator':    ('decks/Fluctuator/Fluctuator.cod', ['Fluctuator']),
    'Hinata':        ('decks/Hinata/Hinata.cod', ['Hinata, Dawn-Crowned']),
    'Cyclone':       ('decks/Unpredictable Cyclone/Unpredictable Cyclone.cod', ['Unpredictable Cyclone']),
    'Treasure Hunt': ('decks/Treasure Hunt/Treasure Hunt.txt', ['Treasure Hunt']),
    'Stompy':        ('decks/Stompy Surprise/Stompy Surprise.cod', []),
    'Merfolk':       ('decks/Merfolk/Merfolk.cod', []),
    'Midrange Burn': ('decks/Midrange Burn/Midrange Burn.cod', []),
    'CMC Burn':      ('decks/CMC Burn/CMC Burn.cod', []),   # shared branch only (read-only)
}
DIG = {'Brainstorm', 'Ponder', 'Preordain', 'Consider', 'Opt', 'Gitaxian Probe', 'Expressive Iteration', 'Gamble',
       'Street Wraith', 'Long-Term Plans', 'Mystic Sanctuary', 'Faithless Looting', 'Sleight of Hand'}
UNCOUNTERABLE = {'Cavern of Souls', 'Aether Vial'}   # card data: colored_creature_only producer / upkeep_adds_charge
DISCARD_SPELLS = ['Thoughtseize', 'Inquisition of Kozilek']

def read(path):
    p = f'{ROOT}/{path}'
    if os.path.exists(p): return open(p).read()
    return subprocess.run(['git', '-C', ROOT, 'show', f'{SHARED}:{path}'], capture_output=True, text=True).stdout

def deck(path):
    txt = read(path)
    if path.endswith('.cod'):
        main = txt.split('<zone name="main">')[1].split('</zone>')[0]
        return [(m.group(2), int(m.group(1))) for m in re.finditer(r'number="(\d+)" name="([^"]+)"', main)]
    out = []
    for line in txt.splitlines():
        m = re.match(r'\s*(\d+)\s+(.+?)\s*$', line)
        if m and not line.lower().startswith('sideboard'): out.append((m.group(2), int(m.group(1))))
    return out

def mv(cost):
    return sum(int(s) if s.isdigit() else (0 if s == 'X' else 1) for s in re.findall(r'\{([^}]+)\}', cost or ''))

def clamp(x, lo, hi): return max(lo, min(hi, x))

def main():
    cards = {x['name']: x for x in json.load(open(f'{ROOT}/src/cards/data/cards.json'))['cards']}
    shared = json.loads(subprocess.run(['git', '-C', ROOT, 'show', f'{SHARED}:src/cards/data/cards.json'],
                                       capture_output=True, text=True).stdout)
    for x in shared['cards']: cards.setdefault(x['name'], x)
    rows = []
    for opp, (path, keys) in DECKS.items():
        dl = deck(path)
        nl = [(n, k) for n, k in dl if 'Land' not in cards[n]['types']]
        N = sum(k for _, k in nl)
        mvs = [(mv(cards[n]['mana_cost']), k) for n, k in nl]
        avg_mv = sum(m * k for m, k in mvs) / N
        cheap = sum(k for m, k in mvs if m <= 2) / N
        dig = clamp(sum(k for n, k in nl if n in DIG) / 8.0, 0, 1)
        unc = clamp(sum(k for n, k in dl if n in UNCOUNTERABLE) / 4.0, 0, 1)
        names = len(nl)
        dmg = [(cards[n].get('parameters', {}).get('damage', 0), k) for n, k in nl]
        burn_share = sum(k for d, k in dmg if d) / N
        avg_dmg = sum(d * k for d, k in dmg if d) / max(1, sum(k for d, k in dmg if d))
        # DEPENDENCY: one-item key buckets => high; a low nonland count => every spell matters; else threat redundancy.
        if N <= 20: dep = 0.9
        elif keys: dep = 0.8
        else: dep = clamp(0.5 - 0.03 * names, 0.1, 0.5)
        key_mv = min(mv(cards[k]['mana_cost']) for k in keys) if keys else avg_mv
        late = clamp((key_mv - 2) / 2.0, 0, 1)     # key costs 4+ => cannot land before turn 3 => counter is up
        early = clamp((4 - key_mv) / 2.0, 0, 1)    # cheap key => discard takes it before it lands
        low_n = clamp((24 - N) / 12.0, 0, 1)       # few nonlands => every spell matters (Treasure Hunt)
        counter = clamp(0.8 + 0.6 * dep * late + 0.4 * low_n - 0.6 * unc - 0.2 * cheap * (1 - dep), 0.3, 1.4)
        disc = {}
        for ds in DISCARD_SPELLS:
            p = cards[ds].get('parameters', {})
            maxmv = p.get('reveal_hand_choose_max_mv')
            legal = 1.0 if maxmv is None else sum(k for m, k in mvs if m <= maxmv) / N
            floor = 0.75 * legal                    # "an early targeted discard spell is almost never bad", if it hits
            f = 0.75 + 0.4 * dep + 0.2 * dep * early - 0.2 * dig - 0.25 * cheap * (1 - dep)
            f = clamp(f * legal, floor, 1.4)
            life = p.get('lose_life_on_resolve', 0)
            if life and burn_share >= 0.5:          # vs a damage-reach plan the life paid offsets the card taken
                f *= clamp((avg_dmg - life) / avg_dmg, 0.2, 1.0)
            disc[ds] = f
        rows.append((opp, N, names, avg_mv, cheap, dig, unc, dep, key_mv, counter, disc['Thoughtseize'],
                     disc['Inquisition of Kozilek'], burn_share, avg_dmg))
    print('| opponent | nonland cards | distinct nonland | avg nonland MV | share MV<=2 | dig | uncounterable | dependency | key MV | COUNTER factor | THOUGHTSEIZE factor | INQUISITION factor |')
    print('|---|---|---|---|---|---|---|---|---|---|---|---|')
    for r in rows:
        print('| %s | %d | %d | %.2f | %.2f | %.2f | %.2f | %.2f | %.1f | %.2f | %.2f | %.2f |' % r[:12])
    print()
    vals = {r[0]: r for r in rows}
    for i, nm in ((9, 'counter'), (10, 'thoughtseize'), (11, 'inquisition')):
        mean = sum(r[i] for r in rows) / len(rows)
        print(f'field mean {nm} = {mean:.2f}; deviation: ' + ', '.join(f'{o} {vals[o][i] - mean:+.2f}' for o in vals))

if __name__ == '__main__':
    main()
