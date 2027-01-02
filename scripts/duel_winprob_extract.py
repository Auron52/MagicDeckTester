#!/usr/bin/env python3
"""Duel win-probability data extraction (docs/design/duel-idea-winprob.md).

Reads duel replay traces (`<job>_gi<N>_duel.json`, format duel-replay-1: omniscient boards of both sides at every step,
plus the result) and writes:

  * an INVENTORY (stdout): games / side-games / positions / keep decisions / vote tables per trace dir and per pairing;
  * `--positions out.csv`: one row per (game, half-turn start, perspective side), features knowable to that side (own hand
    contents, the opponent's hand SIZE only), label = that side won;
  * `--keeps out.jsonl`: one row per (game, side, mulligan decision): the 7 seen, attempt, kept, bottoms, play/draw,
    opponent, label;
  * `--fit`: a pure-Python held-out logistic fit of the position rows (folds grouped by DEAL = the seed pair, because
    A/B arms replay the same deal), AUC / log loss / Brier overall and by round. No numpy needed.

Read-only over the traces; cheap (seconds per hundred games). Usage:
  python3 scripts/duel_winprob_extract.py --cards build/scratch/duel/set11/cards.json \
      --dirs build/scratch/duel/set9/trace build/scratch/duel/set10/trace build/scratch/duel/set11/trace \
      [--positions rows.csv] [--keeps keeps.jsonl] [--fit]
"""
import argparse
import collections
import glob
import json
import math
import os
import re
import sys

SMALL = ['EE', 'Stompy', 'Merfolk', 'Cyclone', 'MBurn']
META = ('dir', 'job', 'deal', 'decided', 'won')
ROUND_CAP = 10


def load_cards(path):
    with open(path) as f:
        data = json.load(f)
    return {c['name']: c for c in data['cards']}


def mana_value(card):
    cost = card.get('mana_cost', '') or ''
    mv = 0
    for sym in re.findall(r'\{([^}]*)\}', cost):
        if sym.isdigit():
            mv += int(sym)
        elif sym in ('X', 'Y'):
            continue
        else:
            mv += 1
    return mv


def pairing_of(job):
    toks = job.split('__')
    decks = [t for t in toks if t in SMALL]
    if len(decks) < 2:
        return None
    return decks[0], decks[1]


def parse_pt(pt):
    try:
        p, t = pt.split('/')
        return int(p), int(t)
    except Exception:
        return 0, 0


class Featurizer:
    def __init__(self, cards):
        self.cards = cards

    def is_land(self, name):
        return 'Land' in self.cards.get(name, {}).get('types', [])

    def burn(self, name):
        c = self.cards.get(name, {})
        t = c.get('types', [])
        if 'Instant' not in t and 'Sorcery' not in t:
            return 0
        d = c.get('parameters', {}).get('damage', 0)
        return d if isinstance(d, int) else 0

    def side(self, b):
        bf = b.get('battlefield', [])
        lands = sum(1 for x in bf if x.get('isLand'))
        untapped = sum(1 for x in bf if x.get('isLand') and not x.get('tapped'))
        crs = [x for x in bf if x.get('isCreature')]
        power = sum(max(0, parse_pt(x.get('pt', '0/0'))[0]) for x in crs)
        tough = sum(max(0, parse_pt(x.get('pt', '0/0'))[1]) for x in crs)
        nonland = sum(1 for x in bf if not x.get('isLand'))
        hand = b.get('hand', [])
        hn = [x.get('cardName', '') for x in hand] if isinstance(hand, list) else []
        lib = b.get('library', [])
        gy = b.get('graveyard', [])
        return {
            'life': b.get('life', 20),
            'lands': lands,
            'untapped': untapped,
            'creatures': len(crs),
            'power': power,
            'tough': tough,
            'nonland_perms': nonland,
            'hand': len(hn) if isinstance(hand, list) else int(hand or 0),
            'hand_names': hn,
            'lib': len(lib) if isinstance(lib, list) else int(lib or 0),
            'gy': len(gy) if isinstance(gy, list) else int(gy or 0),
        }

    def position(self, me, op, rnd, me_active, me_on_play):
        """Features knowable to `me`: own hand contents, the opponent's hand size only."""
        hl = sum(1 for n in me['hand_names'] if self.is_land(n))
        hs = len(me['hand_names']) - hl
        mana_next = me['lands'] + (1 if hl > 0 else 0)
        castable = sum(1 for n in me['hand_names']
                       if not self.is_land(n) and mana_value(self.cards.get(n, {})) <= mana_next)
        hburn = sum(self.burn(n) for n in me['hand_names'])

        def clock(life, power):
            return ROUND_CAP if power <= 0 else min(ROUND_CAP, math.ceil(max(life, 0) / power))

        return {
            'round': min(rnd, ROUND_CAP),
            'me_active': int(me_active),
            'me_on_play': int(me_on_play),
            'life_me': me['life'], 'life_op': op['life'],
            'lands_me': me['lands'], 'lands_op': op['lands'],
            'creat_me': me['creatures'], 'creat_op': op['creatures'],
            'power_me': me['power'], 'power_op': op['power'],
            'tough_me': me['tough'], 'tough_op': op['tough'],
            'perms_me': me['nonland_perms'], 'perms_op': op['nonland_perms'],
            'hand_me': me['hand'], 'hand_op': op['hand'],
            'hand_lands_me': hl, 'hand_spells_me': hs, 'castable_me': castable, 'hand_burn_me': hburn,
            'lib_me': me['lib'], 'lib_op': op['lib'],
            'clock_me': clock(op['life'] - hburn, me['power']),   # turns for my board (+ burn in hand) to kill them
            'clock_op': clock(me['life'], op['power']),           # turns for their board to kill me
        }


def iter_games(dirs):
    for d in dirs:
        for f in sorted(glob.glob(os.path.join(d, '*_duel.json'))):
            try:
                with open(f) as fh:
                    g = json.load(fh)
            except Exception:
                continue
            yield d, f, g


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--cards')
    ap.add_argument('--dirs', nargs='+', default=[])
    ap.add_argument('--fit-csv', help='fit from a --positions CSV written earlier (no trace parsing)')
    ap.add_argument('--positions')
    ap.add_argument('--keeps')
    ap.add_argument('--votes')
    ap.add_argument('--fit', action='store_true')
    ap.add_argument('--folds', type=int, default=5)
    args = ap.parse_args()
    if args.fit_csv:
        rows = []
        with open(args.fit_csv) as fi:
            hdr = fi.readline().strip().split(',')
            for line in fi:
                v = line.strip().split(',')
                r = dict(zip(hdr, v))
                if r['decided'] != '1':
                    continue
                ft = {k: (r[k] if k.startswith('deck_') else float(r[k])) for k in hdr if k not in META}
                rows.append((r['dir'], r['deal'], True, int(r['won']), ft))
        fit_report(rows, args.folds)
        return

    fz = Featurizer(load_cards(args.cards))
    inv = collections.OrderedDict()
    pair_inv = collections.Counter()
    rows = []
    keeps = []
    votes = []
    for d, f, g in iter_games(args.dirs):
        s = inv.setdefault(d, collections.Counter())
        s['files'] += 1
        pr = pairing_of(g.get('job', ''))
        if pr is None:
            s['not_small_set'] += 1
            continue
        winner = g.get('result', {}).get('winner', 'none')
        s['games'] += 1
        s['winner_' + ('none' if winner not in ('A', 'B') else 'decided')] += 1
        deck = {'A': pr[0], 'B': pr[1]}
        sides = g.get('sides', {})
        on_play = {k: bool(sides.get(k, {}).get('onPlay')) for k in 'AB'}
        deal = '%s|%s|%s' % ('__'.join(pr), sides.get('A', {}).get('seed'), sides.get('B', {}).get('seed'))
        pair_inv['%s-%s' % tuple(sorted(pr))] += 1
        nvote = 0
        for st in g.get('steps', []):
            for w in st.get('why', []) or []:
                if 'per-world win:' in w and '<= PLAYED' in w:
                    nvote += 1
                    toks = w.split('per-world win:')[1].split('<=')[0].split('(')[0].split()
                    toks = [t for t in toks if t == 'nw' or re.fullmatch(r'T\d+', t)]
                    actor = st.get('actor')
                    if toks and actor in deck:
                        votes.append({'dir': d, 'job': g.get('job', ''), 'deal': deal, 'deck': deck[actor], 'round': st.get('round', 0),
                                      'k': len(toks), 'won_worlds': sum(1 for t in toks if t != 'nw'),
                                      'won': int(winner == actor), 'decided': int(winner in ('A', 'B'))})
            kind = st.get('kind')
            if st.get('phase') == 'MULLIGAN' and kind in ('KEEP', 'MULLIGAN') and 'action' in st:
                a = st['action']
                side = st.get('actor')
                if side not in deck:
                    continue
                bottoms = []
                m = re.search(r'\(bottoms ([^)]*)\)', st.get('text', ''))
                if m:
                    bottoms = [x.strip() for x in m.group(1).split(',')]
                keeps.append({
                    'dir': d, 'job': g.get('job'), 'deal': deal, 'deck': deck[side],
                    'opp': deck['B' if side == 'A' else 'A'], 'on_play': int(on_play[side]),
                    'attempt': a.get('attempt', 0), 'kept': int(kind == 'KEEP'),
                    'hand': [x.get('cardName') for x in a.get('hand', [])], 'bottoms': bottoms,
                    'won': int(winner == side), 'decided': int(winner in ('A', 'B')),
                })
                s['keep_decisions'] += 1
            if kind == 'TURN' and st.get('round', 0) >= 1:
                active = st.get('actor')
                b = st.get('boards', {})
                if 'A' not in b or 'B' not in b:
                    continue
                sa, sb = fz.side(b['A']), fz.side(b['B'])
                for me_k, me, op in (('A', sa, sb), ('B', sb, sa)):
                    feats = fz.position(me, op, st.get('round', 0), active == me_k, on_play[me_k])
                    feats.update({'deck_me': deck[me_k], 'deck_op': deck['B' if me_k == 'A' else 'A']})
                    rows.append((d, deal, winner in ('A', 'B'), int(winner == me_k), feats, g.get('job', '')))
                    s['positions'] += 1
        s['vote_tables'] += nvote

    print('== inventory (small-set pairings only count as games)')
    hdr = ['files', 'games', 'winner_decided', 'winner_none', 'positions', 'keep_decisions', 'vote_tables',
           'not_small_set']
    print('dir\t' + '\t'.join(hdr))
    for d, c in inv.items():
        print(os.path.relpath(d) + '\t' + '\t'.join(str(c[h]) for h in hdr))
    print('== games per pairing (both seatings pooled)')
    for k, v in sorted(pair_inv.items()):
        print('%s\t%d' % (k, v))

    if args.positions and rows:
        keys = list(rows[0][4].keys())
        with open(args.positions, 'w') as fo:
            fo.write('dir,job,deal,decided,won,' + ','.join(keys) + '\n')
            for d, deal, dec, won, ft, job in rows:
                fo.write('%s,%s,%s,%d,%d,%s\n' % (os.path.relpath(d), job, deal, int(dec), won,
                                                ','.join(str(ft[k]) for k in keys)))
        print('wrote %d position rows -> %s' % (len(rows), args.positions))
    if args.keeps and keeps:
        with open(args.keeps, 'w') as fo:
            for k in keeps:
                fo.write(json.dumps(k) + '\n')
        print('wrote %d keep rows -> %s' % (len(keeps), args.keeps))
    if args.votes and votes:
        with open(args.votes, 'w') as fo:
            for v in votes:
                fo.write(json.dumps(v) + '\n')
        print('wrote %d vote rows -> %s' % (len(votes), args.votes))
    if votes:
        vote_calibration(votes)
    if args.fit:
        fit_report([r[:5] for r in rows if r[2]], args.folds)


def vote_calibration(votes):
    """The current per-world value's calibration: the PLAYED candidate's share of worlds won vs the game result."""
    dec = [v for v in votes if v['decided']]
    print('== vote calibration: PLAYED candidate, share of worlds won -> side won the game (%d decisions)' % len(dec))
    by = collections.defaultdict(lambda: [0, 0])
    for v in dec:
        b = round(8 * v['won_worlds'] / v['k']) if v['k'] else 0
        by[b][0] += 1
        by[b][1] += v['won']
    for b in sorted(by):
        n, w = by[b]
        print('  %d/8 worlds won: n=%d  game won %.2f' % (b, n, w / n))
    sc = [v['won_worlds'] / v['k'] for v in dec if v['k']]
    ys = [v['won'] for v in dec if v['k']]
    print('  AUC of the share of worlds won as a predictor of the game result: %.3f (Brier %.3f)' %
          (auc(sc, ys), sum((p - y) ** 2 for p, y in zip(sc, ys)) / len(ys)))
    for lo, hi, lab in ((1, 1, 'round 1'), (2, 2, 'round 2'), (3, 3, 'round 3'), (4, 4, 'round 4'), (5, 6, 'rounds 5-6'),
                        (7, 99, 'rounds 7+')):
        sub = [v for v in dec if lo <= v['round'] <= hi and v['k']]
        if sub:
            print('    %s: n=%d AUC %.3f' % (lab, len(sub), auc([v['won_worlds'] / v['k'] for v in sub],
                                                               [v['won'] for v in sub])))
    for lo, hi, lab in ((1, 2, 'rounds 1-2'), (3, 4, 'rounds 3-4'), (5, 99, 'rounds 5+')):
        sub = [v for v in dec if lo <= v['round'] <= hi and v['k'] and v['won_worlds'] == v['k']]
        if sub:
            print('  %s, all worlds won: n=%d  game won %.2f' % (lab, len(sub), sum(v['won'] for v in sub) / len(sub)))
    for dk in SMALL:
        sub = [v for v in dec if v['deck'] == dk and v['k'] and v['won_worlds'] == v['k']]
        if sub:
            print('  %s, all worlds won: n=%d  game won %.2f' % (dk, len(sub), sum(v['won'] for v in sub) / len(sub)))


# ---------------------------------------------------------------------------------------------------------------------
# pure-Python logistic regression (Newton / IRLS with ridge), grouped K-fold by deal
NUM = ['round', 'me_active', 'me_on_play', 'life_me', 'life_op', 'lands_me', 'lands_op', 'creat_me', 'creat_op',
       'power_me', 'power_op', 'tough_me', 'tough_op', 'perms_me', 'perms_op', 'hand_me', 'hand_op', 'hand_lands_me',
       'castable_me', 'hand_burn_me', 'clock_me', 'clock_op']


def design(ft, with_deck):
    x = [1.0] + [float(ft[k]) for k in NUM]
    if with_deck:
        for dk in SMALL[1:]:
            x.append(1.0 if ft['deck_me'] == dk else 0.0)
        for dk in SMALL[1:]:
            x.append(1.0 if ft['deck_op'] == dk else 0.0)
    return x


def solve(a, b):
    n = len(b)
    m = [row[:] + [b[i]] for i, row in enumerate(a)]
    for c in range(n):
        p = max(range(c, n), key=lambda r: abs(m[r][c]))
        m[c], m[p] = m[p], m[c]
        if abs(m[c][c]) < 1e-12:
            continue
        for r in range(n):
            if r != c:
                f = m[r][c] / m[c][c]
                if f:
                    for k in range(c, n + 1):
                        m[r][k] -= f * m[c][k]
    return [m[i][n] / m[i][i] if abs(m[i][i]) > 1e-12 else 0.0 for i in range(n)]


def standardize(X):
    n, p = len(X), len(X[0])
    mu = [sum(r[j] for r in X) / n for j in range(p)]
    sd = [math.sqrt(sum((r[j] - mu[j]) ** 2 for r in X) / n) or 1.0 for j in range(p)]
    mu[0], sd[0] = 0.0, 1.0
    return mu, sd


def fit_logit(X, y, lam=1.0, iters=12):
    p = len(X[0])
    w = [0.0] * p
    for _ in range(iters):
        g = [0.0] * p
        h = [[0.0] * p for _ in range(p)]
        for xi, yi in zip(X, y):
            z = sum(a * b for a, b in zip(w, xi))
            pr = 1.0 / (1.0 + math.exp(-max(-30, min(30, z))))
            r = pr * (1 - pr)
            for j in range(p):
                g[j] += (pr - yi) * xi[j]
                xr = xi[j] * r
                if xr:
                    hj = h[j]
                    for k in range(j, p):
                        hj[k] += xr * xi[k]
        for j in range(p):
            for k in range(j):
                h[j][k] = h[k][j]
            if j:
                g[j] += lam * w[j]
                h[j][j] += lam
        step = solve(h, g)
        w = [a - b for a, b in zip(w, step)]
        if max(abs(s) for s in step) < 1e-6:
            break
    return w


def auc(scores, labels):
    pairs = sorted(zip(scores, labels))
    pos = sum(labels)
    neg = len(labels) - pos
    if pos == 0 or neg == 0:
        return float('nan')
    rank_sum, i = 0.0, 0
    while i < len(pairs):
        j = i
        while j < len(pairs) and pairs[j][0] == pairs[i][0]:
            j += 1
        avg = (i + j + 1) / 2.0
        rank_sum += avg * sum(l for _, l in pairs[i:j])
        i = j
    return (rank_sum - pos * (pos + 1) / 2.0) / (pos * neg)


def metrics(ps, ys):
    ll = -sum(y * math.log(max(p, 1e-9)) + (1 - y) * math.log(max(1 - p, 1e-9)) for p, y in zip(ps, ys)) / len(ys)
    br = sum((p - y) ** 2 for p, y in zip(ps, ys)) / len(ys)
    return auc(ps, ys), ll, br


def fit_report(rows, folds):
    if not rows:
        print('no decided rows to fit')
        return
    deals = sorted({r[1] for r in rows})
    fold_of = {dl: i % folds for i, dl in enumerate(deals)}
    for with_deck in (False, True):
        preds = [None] * len(rows)
        for k in range(folds):
            tr = [i for i, r in enumerate(rows) if fold_of[r[1]] != k]
            te = [i for i, r in enumerate(rows) if fold_of[r[1]] == k]
            Xtr = [design(rows[i][4], with_deck) for i in tr]
            mu, sd = standardize(Xtr)
            Xtr = [[(v - m) / s for v, m, s in zip(x, mu, sd)] for x in Xtr]
            w = fit_logit(Xtr, [rows[i][3] for i in tr])
            for i in te:
                x = [(v - m) / s for v, m, s in zip(design(rows[i][4], with_deck), mu, sd)]
                z = sum(a * b for a, b in zip(w, x))
                preds[i] = 1.0 / (1.0 + math.exp(-max(-30, min(30, z))))
        ys = [r[3] for r in rows]
        base = sum(ys) / len(ys)
        a, ll, br = metrics(preds, ys)
        print('== held-out logistic (%d folds by deal; %d rows, %d deals; deck one-hots=%s)' %
              (folds, len(rows), len(deals), with_deck))
        print('overall: AUC %.3f  logloss %.3f (const %.3f)  Brier %.3f (const %.3f)' %
              (a, ll, -(base * math.log(base) + (1 - base) * math.log(1 - base)), br, base * (1 - base)))
        by = collections.defaultdict(list)
        for p, r in zip(preds, rows):
            by[min(r[4]['round'], 8)].append((p, r[3]))
        for rd in sorted(by):
            ps, yy = zip(*by[rd])
            a, ll, br = metrics(ps, yy)
            print('  round %s%s: n=%d AUC %.3f logloss %.3f Brier %.3f' %
                  (rd, '+' if rd == 8 else '', len(yy), a, ll, br))
        bydeck = collections.defaultdict(list)
        for p, r in zip(preds, rows):
            bydeck[r[4]['deck_me']].append((p, r[3]))
        for dk in SMALL:
            if bydeck[dk]:
                ps, yy = zip(*bydeck[dk])
                a, ll, br = metrics(ps, yy)
                print('  deck %s: n=%d AUC %.3f Brier %.3f' % (dk, len(yy), a, br))


if __name__ == '__main__':
    main()
