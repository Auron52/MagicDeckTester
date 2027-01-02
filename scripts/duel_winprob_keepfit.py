#!/usr/bin/env python3
"""W1 stage K0 prototype (docs/design/duel-idea-winprob.md section 4, W1): how predictable is a duel side's result
from its KEPT opening hand? Held-out logistic (folds grouped by deal) on the final keeps that
scripts/duel_winprob_extract.py writes with --keeps. Crude card features from cards.json only (no deck buckets yet).

usage: duel_winprob_keepfit.py --cards <cards.json> --keeps keeps.jsonl [--folds 5]
"""
import argparse
import collections
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import duel_winprob_extract as ex  # noqa: E402


def hand_features(hand, bottoms, cards):
    kept = list(hand)
    for b in bottoms:
        if b in kept:
            kept.remove(b)
    f = collections.Counter()
    lands = [n for n in kept if 'Land' in cards.get(n, {}).get('types', [])]
    spells = [n for n in kept if n not in lands]
    f['cards'] = len(kept)
    f['lands'] = len(lands)
    f['lands_sq'] = (len(lands) - 2.5) ** 2
    for n in spells:
        c = cards.get(n, {})
        mv = ex.mana_value(c)
        t = c.get('types', [])
        f['mv_le1'] += mv <= 1
        f['mv_le2'] += mv <= 2
        f['mv_le3'] += mv <= 3
        f['mv_ge5'] += mv >= 5
        if 'Creature' in t:
            f['creatures'] += 1
            p = c.get('power', 0)
            f['cheap_power'] += p if isinstance(p, int) and mv <= 3 else 0
        d = c.get('parameters', {}).get('damage', 0)
        if ('Instant' in t or 'Sorcery' in t) and isinstance(d, int) and d > 0:
            f['burn'] += d
        elif 'Instant' in t:
            f['instants'] += 1
    f['castable_t2'] = f['mv_le2'] if len(lands) >= 2 else f['mv_le1']
    return f


NAMES = ['cards', 'lands', 'lands_sq', 'mv_le1', 'mv_le2', 'mv_le3', 'mv_ge5', 'creatures', 'cheap_power', 'burn',
         'instants', 'castable_t2']


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--cards', required=True)
    ap.add_argument('--keeps', required=True)
    ap.add_argument('--folds', type=int, default=5)
    args = ap.parse_args()
    cards = ex.load_cards(args.cards)
    rows = [json.loads(l) for l in open(args.keeps)]
    rows = [r for r in rows if r['kept'] and r['decided']]
    Xb, Xf, y, deal, deck = [], [], [], [], []
    for r in rows:
        f = hand_features(r['hand'], r['bottoms'], cards)
        base = [1.0, float(f['cards']), float(r['on_play'])]
        base += [1.0 if r['deck'] == d else 0.0 for d in ex.SMALL[1:]]
        base += [1.0 if r['opp'] == d else 0.0 for d in ex.SMALL[1:]]
        base += [float(f['cards']) if r['deck'] == d else 0.0 for d in ex.SMALL]   # each deck its own mulligan cost
        full = base + [float(f[k]) for k in NAMES[1:]]
        full += [float(f['lands']) if r['deck'] == d else 0.0 for d in ex.SMALL]   # each deck its own land count
        Xb.append(base)
        Xf.append(full)
        y.append(r['won'])
        deal.append(r['deal'])
        deck.append(r['deck'])
    deals = sorted(set(deal))
    fold_of = {dl: i % args.folds for i, dl in enumerate(deals)}
    for name, X in (('deck + opp + cards kept + play (no hand content)', Xb), ('+ hand content', Xf)):
        preds = [0.0] * len(X)
        for k in range(args.folds):
            tr = [i for i in range(len(X)) if fold_of[deal[i]] != k]
            te = [i for i in range(len(X)) if fold_of[deal[i]] == k]
            Xt = [X[i] for i in tr]
            mu, sd = ex.standardize(Xt)
            Xt = [[(a - m) / s for a, m, s in zip(x, mu, sd)] for x in Xt]
            w = ex.fit_logit(Xt, [y[i] for i in tr], lam=3.0)
            for i in te:
                x = [(a - m) / s for a, m, s in zip(X[i], mu, sd)]
                z = sum(a * b for a, b in zip(w, x))
                preds[i] = 1.0 / (1.0 + ex.math.exp(-max(-30, min(30, z))))
        a, ll, br = ex.metrics(preds, y)
        print('%-52s n=%d deals=%d AUC %.3f logloss %.3f Brier %.3f' % (name, len(y), len(deals), a, ll, br))
        for d in ex.SMALL:
            idx = [i for i in range(len(y)) if deck[i] == d]
            if idx:
                print('    %-8s n=%d AUC %.3f' % (d, len(idx), ex.auc([preds[i] for i in idx], [y[i] for i in idx])))


if __name__ == '__main__':
    main()
