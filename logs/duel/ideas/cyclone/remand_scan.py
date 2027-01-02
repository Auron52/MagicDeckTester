#!/usr/bin/env python3
"""Scan duel traces (read only) for (a) Remand casts and whether they target the caster's OWN spell (self-Remand),
and (b) cycler cycles (Street Wraith / Curator of Mysteries) made with no Unpredictable Cyclone on the caster's battlefield.
Usage: remand_scan.py <trace_dir> [<trace_dir> ...]
"""
import json, sys, glob, os, re, collections

CYCLERS = {"Street Wraith", "Curator of Mysteries"}


def bf_names(step, actor):
    b = (step.get('boards') or {}).get(actor) or {}
    return [c.get('cardName') for c in b.get('battlefield', [])]


def hand_names(step, actor):
    b = (step.get('boards') or {}).get(actor) or {}
    return [c.get('cardName') for c in b.get('hand', [])]


tot = collections.Counter()
rows_self, rows_cyc = [], []
games = 0
for d in sys.argv[1:]:
    for f in sorted(glob.glob(os.path.join(d, '*_duel.json'))):
        job = os.path.basename(f).rsplit('_gi', 1)[0]
        if 'Cyclone' not in job:
            continue
        try:
            g = json.load(open(f))
        except Exception:
            continue
        games += 1
        t = job.split('__')
        A, B = (t[2], t[3]) if t[0] == 'AB' else (t[1], t[2])
        cyc_side = 'A' if A == 'Cyclone' else 'B'
        steps = g.get('steps', [])
        last_cast = None
        for i, s in enumerate(steps):
            a = s.get('action') or {}
            actor = s.get('actor')
            if a.get('cardName') == 'Remand' and actor == cyc_side:
                tot['remand_any_kind_' + str(s.get('kind'))] += 1
            if s.get('kind') == 'CAST_SPELL':
                nm = a.get('cardName')
                paid = a.get('manaPaid', '') or ''
                if nm == 'Remand' and actor == cyc_side:
                    tot['remand_cyc'] += 1
                    m = re.search(r'target: ([^,]+),', paid)
                    tgt = m.group(1) if m else '?'
                    own = last_cast is not None and last_cast[0] == actor and last_cast[1] == tgt
                    if own:
                        tot['self_remand'] += 1
                        free = 'free' in (last_cast[2] or '')
                        # a Cyclone already on our battlefield besides the one just cast (surplus)
                        bf = bf_names(s, actor)
                        surplus = tgt == 'Unpredictable Cyclone' and bf.count('Unpredictable Cyclone') >= 1
                        rows_self.append((job, s['round'], s['seq'], tgt, 'free' if free else 'paid', surplus))
                last_cast = (actor, nm, paid)
            if s.get('kind') == 'DISCARD' and actor == cyc_side and a.get('cardName') in CYCLERS:
                # a cycle: the discard is followed by a draw or a Cyclone reveal
                nxt = steps[i + 1] if i + 1 < len(steps) else {}
                if nxt.get('kind') in ('DRAW', 'REVEAL') or (nxt.get('action') or {}).get('source', '').startswith('Curator'):
                    tot['cycle'] += 1
                    bf = bf_names(s, actor)
                    if 'Unpredictable Cyclone' not in bf:
                        tot['cycle_no_cyc'] += 1
                        hand = hand_names(s, actor)
                        rows_cyc.append((job, s['round'], s['seq'], a.get('cardName'),
                                         'Cyclone in hand' if 'Unpredictable Cyclone' in hand else 'no Cyclone in hand'))
print(f'games scanned (Cyclone involved): {games}')
def deal(job):
    t = job.split('__')
    return '__'.join(t[2:]) if t[0] == 'AB' else job
print('distinct self-Remand deal/seq:', len({(deal(r[0]), r[1], r[2]) for r in rows_self}))
print('distinct no-Cyclone cycles deal/seq:', len({(deal(r[0]), r[1], r[2]) for r in rows_cyc}),
      ' of which no Cyclone in hand:', len({(deal(r[0]), r[1], r[2]) for r in rows_cyc if r[4] == 'no Cyclone in hand'}))
print(dict(tot))
print('\n== self-Remands (job, round, seq, target, free/paid, surplus Cyclone)')
for r in rows_self:
    print('  ', r)
print('\n== cycler cycles with no Cyclone on the battlefield')
for r in rows_cyc:
    print('  ', r)
