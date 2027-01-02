#!/usr/bin/env python3
"""spd-prunecyc: how much of Unpredictable Cyclone's root menu is the Ulamog cast-trigger-target (CTT) axis?

For every Cyclone decision in a duel trace dir (<job>_duel.json, the acting side's 'why' block), estimate:
  ctt_live  -- an Ulamog in hand (hard cast / Seething Song line), or a Cyclone of ours on the battlefield with a
               creature cycler in hand and an Ulamog still unseen (the walk's CycleSeedCastTriggerTargets);
  W_full    -- CastTriggerOptionCount(class sizes, n) over BOTH sides' permanents (the engine's width, classes
               approximated as (controller, name, tapped)), n = 2 for Ceaseless Hunger (1 for Gyre only);
  W_opp     -- the same over the opponent's classes only;  W_top -- over the top min(4, #opp classes) opposing classes.
Reports opts (max root options per world/pass) split by ctt_live, and the implied share of root plans that are
CTT variants: an upper-bound share (W_full-1)/W_full of the CTT-carrying plans.
Usage: ctt_scan.py <trace dir> [--prefix S11__]
"""
import json, os, re, sys, collections
OPTS = re.compile(r'(\d+)=d(\d+)/([\w-]+)/(\d+) opts')
ULA = {"Ulamog, the Ceaseless Hunger": 2, "Ulamog, the Infinite Gyre": 1}
CYCLERS = {"Street Wraith", "Curator of Mysteries"}
def count(counts, n, frm=0):
    if n == 0: return 1
    t = 0
    for i in range(frm, len(counts)):
        for take in range(1, min(n, counts[i]) + 1): t += count(counts, n - take, i + 1)
    return t
def side_decks(job):
    p = job.split('__')
    return (p[2], p[3]) if p[0] == 'AB' else (p[1], p[2])
def classes(bf, ctrl):
    c = collections.Counter((ctrl, e['cardName'], e.get('tapped')) for e in bf)
    return list(c.values())
def main():
    d = sys.argv[1]; prefix = None
    if '--prefix' in sys.argv: prefix = sys.argv[sys.argv.index('--prefix') + 1]
    agg = collections.defaultdict(lambda: [0, 0, 0.0, 0.0, 0.0])  # n, opts, ctt_upper, opp_keep, top_keep
    ex = []
    for fn in sorted(os.listdir(d)):
        if not fn.endswith('_duel.json'): continue
        if prefix and not fn.startswith(prefix): continue
        try: g = json.load(open(os.path.join(d, fn)))
        except Exception: continue
        job = g['job']; da, db = side_decks(job)
        for s in g['steps']:
            w = s.get('why'); a = s.get('actor')
            if not w or a not in ('A', 'B'): continue
            me_deck = da if a == 'A' else db; opp_deck = db if a == 'A' else da
            if me_deck != 'Cyclone': continue
            mx = 0
            for line in w:
                for m in OPTS.finditer(line): mx = max(mx, int(m.group(4)))
            if mx == 0: continue
            o = 'B' if a == 'A' else 'A'
            me_b = s['boards'][a]; op_b = s['boards'][o]
            hand = [c['cardName'] for c in me_b['hand']]
            bfn = [e['cardName'] for e in me_b['battlefield']]
            seen = collections.Counter(hand + bfn + [c['cardName'] for c in me_b.get('graveyard', [])]
                                       + [c['cardName'] for c in me_b.get('exile', [])])
            n = max([ULA[h] for h in hand if h in ULA] + [0])
            walk = (('Unpredictable Cyclone' in bfn or 'Unpredictable Cyclone' in hand) and any(h in CYCLERS for h in hand))
            if walk:
                unseen = [u for u in ULA if seen[u] < 1]
                if unseen: n = max(n, max(ULA[u] for u in unseen))
            key = (opp_deck, 'ctt' if n else 'no')
            r = agg[key]; r[0] += 1; r[1] += mx
            if n:
                cf = classes(me_b['battlefield'], 0) + classes(op_b['battlefield'], 1) + [1]  # +1: the land drop
                co = classes(op_b['battlefield'], 1)
                wf = count(cf, n); wo = max(1, count(co, n)); wt = max(1, count(sorted(co, reverse=True)[:4], n))
                r[2] += mx * (wf - 1) / wf if wf > 1 else 0
                r[3] += mx * (1 - wo / wf) if wf > 1 else 0   # share removed keeping every opposing option
                r[4] += mx * (1 - wt / wf) if wf > 1 else 0
                ex.append((mx, wf, wo, job, s['seq'], s['turn'], n))
    tot_all = sum(v[1] for v in agg.values())
    print(f'Cyclone decisions with opts>0; total opts-sum {tot_all}')
    for k in sorted(agg):
        n_, o, u, ko, kt = agg[k]
        print(f'  vs {k[0]:8s} {k[1]:3s}: decisions {n_:5d} opts-sum {o:8d} ({100*o/tot_all:5.1f}%)'
              + (f'  CTT-upper {100*u/max(1,o):5.1f}%  opp-only cut {100*ko/max(1,o):5.1f}%  top4 cut {100*kt/max(1,o):5.1f}%' if k[1]=='ctt' else ''))
    ex.sort(reverse=True)
    print('largest CTT-live decisions (opts, W_full, W_opp, job, seq, T, n):')
    for e in ex[:12]: print('  ', e)
main()
