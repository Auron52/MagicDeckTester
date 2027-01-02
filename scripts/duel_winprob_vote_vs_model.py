#!/usr/bin/env python3
"""Does a learned position model carry information the NC-K vote's per-world win count does not?
(docs/design/duel-idea-winprob.md, section 2.)

Joins each vote row (a PLAYED candidate's share of worlds won, at one of the side's decisions in a round) with the
position row of the same game / round / side (the half-turn start), then reports held-out (folds by deal) AUC and
Brier of: the vote share alone, the position model alone, and a logistic on both. Inputs are the files
scripts/duel_winprob_extract.py writes with --positions and --votes.
"""
import argparse
import collections
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import duel_winprob_extract as ex  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--positions', required=True)
    ap.add_argument('--votes', required=True)
    ap.add_argument('--folds', type=int, default=5)
    args = ap.parse_args()

    pos = {}
    with open(args.positions) as fi:
        hdr = fi.readline().strip().split(',')
        for line in fi:
            r = dict(zip(hdr, line.strip().split(',')))
            if r['decided'] != '1':
                continue
            ft = {k: (r[k] if k.startswith('deck_') else float(r[k])) for k in hdr if k not in ex.META}
            # one row per (game, round, side): the side is identified by its deck + seat-free key (deck_me)
            key = (r['dir'], r['job'], int(ft['round']), ft['deck_me'])
            pos.setdefault(key, (r['deal'], int(r['won']), ft))
    joined = []
    for line in open(args.votes):
        v = json.loads(line)
        if not v['decided'] or not v['k']:
            continue
        key = (os.path.relpath(v['dir']), v['job'], min(v['round'], ex.ROUND_CAP), v['deck'])
        if key in pos:
            deal, won, ft = pos[key]
            joined.append((deal, won, v['won_worlds'] / v['k'], ft))
    if not joined:
        print('no joined rows')
        return
    # mirror-deck games (same deck both seats) cannot be keyed by deck; they are absent from the small set anyway
    deals = sorted({j[0] for j in joined})
    fold_of = {dl: i % args.folds for i, dl in enumerate(deals)}
    arms = {
        'vote share alone': lambda ft, sh: [1.0, sh],
        'position model alone': lambda ft, sh: ex.design(ft, True),
        'position model + vote share': lambda ft, sh: ex.design(ft, True) + [sh],
    }
    ys = [j[1] for j in joined]
    print('%d decisions joined (%d deals)' % (len(joined), len(deals)))
    for name, fx in arms.items():
        preds = [0.0] * len(joined)
        for k in range(args.folds):
            tr = [i for i, j in enumerate(joined) if fold_of[j[0]] != k]
            te = [i for i, j in enumerate(joined) if fold_of[j[0]] == k]
            X = [fx(joined[i][3], joined[i][2]) for i in tr]
            mu, sd = ex.standardize(X)
            X = [[(a - m) / s for a, m, s in zip(x, mu, sd)] for x in X]
            w = ex.fit_logit(X, [ys[i] for i in tr])
            for i in te:
                x = [(a - m) / s for a, m, s in zip(fx(joined[i][3], joined[i][2]), mu, sd)]
                z = sum(a * b for a, b in zip(w, x))
                preds[i] = 1.0 / (1.0 + math.exp(-max(-30, min(30, z))))
        a, ll, br = ex.metrics(preds, ys)
        by = collections.defaultdict(list)
        for p, j in zip(preds, joined):
            by[min(int(j[3]['round']), 5)].append((p, j[1]))
        rounds = '  '.join('r%d%s %.3f' % (rd, '+' if rd == 5 else '', ex.auc(*zip(*by[rd])) if False else
                                          ex.auc([p for p, _ in by[rd]], [y for _, y in by[rd]])) for rd in sorted(by))
        print('%-30s AUC %.3f  logloss %.3f  Brier %.3f   by round: %s' % (name, a, ll, br, rounds))


if __name__ == '__main__':
    main()
