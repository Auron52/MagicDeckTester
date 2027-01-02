#!/usr/bin/env python3
"""spd-prunecyc P3 reach: CPU other decks spend FORECASTING Enchanted Evening ([duel-turn] dev_ms of EE's opponent) in
rounds where EE's next real turn starts with a Parallax Wave on its battlefield (the forecast's EE turns can activate it
on its own main phase; sampled forecast worlds can also draw one, so this is a floor). Plus EE's own search in
half-turns with a Wave out (the MTG_EE_WAVE_WINDOWS reach, for comparison).
Usage: eewave_cpu.py <set dir>"""
import json, os, re, sys, collections
KV = re.compile(r'(\w+)=(\S+)')
def decks(job):
    p = job.split('__'); return (p[2], p[3]) if p[0] == 'AB' else (p[1], p[2])
root = sys.argv[1]
turns = {}
for line in open(os.path.join(root, 'batch.err'), errors='replace'):
    if not line.startswith('[duel-turn]'): continue
    k = dict(KV.findall(line))
    if 'cpu_ms' not in k or 'round' not in k: continue
    turns[(k['job'], int(k['round']), k['side'])] = (int(k['cpu_ms']), int(k['dev_ms']))
wave = set()
for fn in os.listdir(os.path.join(root, 'trace')):
    if not fn.endswith('_duel.json'): continue
    try: g = json.load(open(os.path.join(root, 'trace', fn)))
    except Exception: continue
    job = g['job']; da, db = decks(job)
    for s in g['steps']:
        a = s.get('active') or s.get('actor')
        if a not in ('A', 'B') or (da if a == 'A' else db) != 'EE' or s.get('round', 0) <= 0: continue
        if any(e['cardName'] == 'Parallax Wave' for e in s['boards'][a]['battlefield']): wave.add((job, s['round'], a))
own = collections.Counter(); fc = collections.Counter()
for (job, r, side), (cpu, dev) in turns.items():
    da, db = decks(job); me = da if side == 'A' else db; other = 'B' if side == 'A' else 'A'
    if me == 'EE': own['live' if (job, r, side) in wave else 'no'] += cpu - dev
    elif (db if side == 'A' else da) == 'EE':
        nr = r if side == 'A' else r + 1
        fc['live' if (job, nr, other) in wave else 'no'] += dev
for name, c in (('EE own search', own), ('Forecasting EE', fc)):
    t = sum(c.values()) or 1
    print(f'{name}: total {t/3.6e6:.1f} CPU-h; Wave-out {c["live"]/3.6e6:.1f} h ({100*c["live"]/t:.1f}%)')
