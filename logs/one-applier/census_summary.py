#!/usr/bin/env python3
"""Summarise MTG_ONE_APPLY_CENSUS records (one JSON line per real main phase).

usage: census_summary.py <census.jsonl> [--examples N] [--deck NAME] [--field F]
Per deck and depth class (d0 = depth 0, srch = depth > 0): phases, % equal (fingerprint), % equal-or-both-won,
% full GameState equality, breakpoint share, re-solve share, apply times. Then the first-differing-field histogram
and the difference signatures with examples.
"""
import json, re, sys, collections, statistics

def deck_of(job):
    m = re.match(r'^(.*)_(smoke|regression|overnight)_d(\d+)_s(\d+)$', job)
    return m.group(1) if m else job

def load(path):
    out = []
    with open(path, errors='replace') as f:
        for ln in f:
            ln = ln.strip()
            if not ln.startswith('{'):
                continue
            try:
                out.append(json.loads(ln))
            except json.JSONDecodeError:
                pass
    return out

def main():
    args = sys.argv[1:]
    path = args[0]
    nex = int(args[args.index('--examples') + 1]) if '--examples' in args else 2
    only = args[args.index('--deck') + 1] if '--deck' in args else None
    recs = [r for r in load(path) if r.get('status') == 'done']
    other = collections.Counter(r.get('status') for r in load(path) if r.get('status') != 'done')
    if only:
        recs = [r for r in recs if deck_of(r['job']) == only]
    print(f"records done={len(recs)} other={dict(other)}")
    rows = collections.defaultdict(list)
    for r in recs:
        rows[(deck_of(r['job']), 'd0' if r['depth'] == 0 else 'srch')].append(r)
    hdr = f"{'deck':28s} {'cls':4s} {'phases':>7s} {'eq%':>6s} {'eqW%':>6s} {'full%':>6s} {'bp%':>5s} {'pin%':>5s} {'rslv%':>6s} {'ent>1%':>6s} {'thr':>4s} {'apply_ms':>9s} {'exec_net':>9s} {'exec_slv':>9s}"
    print(hdr)
    tot = collections.Counter()
    worst = []
    for (deck, cls), rs in sorted(rows.items()):
        n = len(rs)
        eq = sum(r['equal'] for r in rs)
        eqw = sum(1 for r in rs if r['equal'] or r['both_won'])
        full = sum(r['full_eq'] for r in rs)
        bp = sum(1 for r in rs if r['bp_mask'])
        pin = sum(r['pinned'] for r in rs)
        rs_ = sum(1 for r in rs if r['exec_solves'] > 0 or r['exec_bp_resolves'] > 0)
        ent = sum(1 for r in rs if r['entries'] > 1)
        thr = sum(r['apply_threw'] for r in rs)
        am = statistics.mean(r['apply_ms'] for r in rs)
        en = statistics.mean(r['exec_net_ms'] for r in rs)
        es = statistics.mean(r['exec_solve_ms'] for r in rs)
        print(f"{deck[:28]:28s} {cls:4s} {n:7d} {100*eq/n:6.1f} {100*eqw/n:6.1f} {100*full/n:6.1f} {100*bp/n:5.1f} {100*pin/n:5.1f} {100*rs_/n:6.1f} {100*ent/n:6.1f} {thr:4d} {am:9.3f} {en:9.3f} {es:9.3f}")
        worst.append((100*eqw/n, deck, cls, n))
        tot.update(n=n, eq=eq, eqw=eqw, full=full, bp=bp, rs=rs_)
    n = tot['n'] or 1
    print(f"TOTAL phases={tot['n']} eq%={100*tot['eq']/n:.2f} eqW%={100*tot['eqw']/n:.2f} full%={100*tot['full']/n:.2f} bp%={100*tot['bp']/n:.2f} resolve%={100*tot['rs']/n:.2f}")
    print("\nlowest equal-or-both-won decks:")
    for w in sorted(worst)[:15]:
        print(f"  {w[0]:6.1f}% {w[1]} {w[2]} (n={w[3]})")
    diff = [r for r in recs if not r['equal'] and not r['both_won']]
    print(f"\nnon-equal (excluding both-won) records: {len(diff)}")
    ff = collections.Counter(r['diffs'][0]['f'] for r in diff if r['diffs'])
    print("first differing field:", dict(ff.most_common()))
    sig = collections.defaultdict(list)
    for r in diff:
        fields = '+'.join(d['f'] for d in r['diffs'][:3])
        flags = ('bp' if r['bp_mask'] else '') + ('R' if (r['exec_solves'] or r['exec_bp_resolves']) else '') + ('E' if r['entries'] > 1 else '')
        sig[(deck_of(r['job']), 'd0' if r['depth'] == 0 else 'srch', r['src'], fields, flags)].append(r)
    print(f"\nsignatures: {len(sig)}")
    for k, rs in sorted(sig.items(), key=lambda kv: -len(kv[1])):
        print(f"\n== {len(rs):5d}  deck={k[0]} cls={k[1]} src={k[2]} fields={k[3]} flags={k[4] or '-'}")
        for r in rs[:nex]:
            print(f"   job={r['job']} gi={r['gi']} seed={r['seed']} T{r['turn']} {r['phase']} entries={r['entries']} solves={r['exec_solves']} bpres={r['exec_bp_resolves']} plan={r.get('plan','')[:300]}")
            for d in r['diffs'][:4]:
                print(f"      {d['f']}: exec_only=[{d['exec_only'][:250]}] apply_only=[{d['apply_only'][:250]}]")

if __name__ == '__main__':
    main()
