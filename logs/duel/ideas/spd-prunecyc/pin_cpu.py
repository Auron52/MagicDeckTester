#!/usr/bin/env python3
"""spd-prunecyc (pin_cpu.py, a copy of ctt_cpu.py with the P2 predicate): Cyclone OWN-search CPU (cpu_ms - dev_ms of [duel-turn]) in half-turns where the Ulamog cast-trigger
target axis is live (ctt_scan.py's test) vs not. Also the forecast-side view: the CPU other decks spend forecasting
Cyclone ([duel-turn] dev_ms of the non-Cyclone side) in rounds where Cyclone's NEXT turn has the axis live.
Usage: ctt_cpu.py <set dir with batch.err and trace/>"""
import json, os, re, sys, collections
sys.path.insert(0, os.path.dirname(__file__))
KV = re.compile(r'(\w+)=(\S+)')
ULA = {"Ulamog, the Ceaseless Hunger": 2, "Ulamog, the Infinite Gyre": 1}
CYCLERS = {"Street Wraith", "Curator of Mysteries"}
def decks(job):
    p = job.split('__'); return (p[2], p[3]) if p[0] == 'AB' else (p[1], p[2])
def live(me_b):
    """P2's reach: an Unpredictable Cyclone of ours on the battlefield or in hand, and a creature cycler in hand (every
    such cycle seed carries the free-cast take / decline pins)."""
    hand = [c['cardName'] for c in me_b['hand']]; bfn = [e['cardName'] for e in me_b['battlefield']]
    return ('Unpredictable Cyclone' in bfn or 'Unpredictable Cyclone' in hand) and any(h in CYCLERS for h in hand)
def live_ctt(me_b):
    hand = [c['cardName'] for c in me_b['hand']]; bfn = [e['cardName'] for e in me_b['battlefield']]
    if any(h in ULA for h in hand): return True
    if ('Unpredictable Cyclone' in bfn or 'Unpredictable Cyclone' in hand) and any(h in CYCLERS for h in hand):
        seen = set(hand + bfn + [c['cardName'] for c in me_b.get('graveyard', [])] + [c['cardName'] for c in me_b.get('exile', [])])
        return any(u not in seen for u in ULA)
    return False
def main():
    root = sys.argv[1]
    turns = {}
    for line in open(os.path.join(root, 'batch.err'), errors='replace'):
        if not line.startswith('[duel-turn]'): continue
        k = dict(KV.findall(line))
        if 'cpu_ms' not in k or 'round' not in k: continue
        turns[(k['job'], int(k['round']), k['side'])] = (int(k['cpu_ms']), int(k['dev_ms']))
    live_rs = set()   # (job, round, side) where Cyclone's turn has the axis live at some step of its own
    for fn in os.listdir(os.path.join(root, 'trace')):
        if not fn.endswith('_duel.json'): continue
        try: g = json.load(open(os.path.join(root, 'trace', fn)))
        except Exception: continue
        job = g['job']; da, db = decks(job)
        for s in g['steps']:
            a = s.get('active') or s.get('actor')
            if a not in ('A', 'B'): continue
            if (da if a == 'A' else db) != 'Cyclone': continue
            if s.get('round', 0) <= 0: continue
            if live(s['boards'][a]): live_rs.add((job, s['round'], a))
    own = collections.Counter(); fc = collections.Counter()
    for (job, r, side), (cpu, dev) in turns.items():
        da, db = decks(job); me = da if side == 'A' else db
        other = 'B' if side == 'A' else 'A'
        if me == 'Cyclone':
            own[('live' if (job, r, side) in live_rs else 'no')] += cpu - dev
        elif (db if side == 'A' else da) == 'Cyclone':
            # the forecast of Cyclone made on this half-turn covers Cyclone's next turns (same round if Cyclone is B
            # and this side is A, else the next round): attribute to 'live' if Cyclone's next turn has the axis live
            nr = r if side == 'A' else r + 1
            fc[('live' if (job, nr, other) in live_rs else 'no')] += dev
    def pr(name, c):
        t = sum(c.values()) or 1
        print(f'{name}: total {t/3.6e6:.1f} CPU-h; axis-live {c["live"]/3.6e6:.1f} h ({100*c["live"]/t:.1f}%), not {c["no"]/3.6e6:.1f} h')
    pr('Cyclone own search (cpu-dev)', own)
    pr('Forecasting Cyclone (other side dev_ms)', fc)
main()
