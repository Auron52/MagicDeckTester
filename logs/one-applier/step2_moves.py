#!/usr/bin/env python3
"""One-applier STEP 2: which games did MTG_ONE_APPLIER=1 move, and does every move have a census difference?

usage: step2_moves.py <run wins dir> <gt wins dir> <lever-OFF census jsonl> [--examples N] [--step3b]

A game MOVES when its (win_turn, play digest) line differs from ground truth. The step-2 bar: every moved game has a
lever-applied phase (first verdict "apply" in the lever-OFF census) that the census saw differ -- the fingerprint
(equal=0 and not both_won), the full GameState (full_eq=0; full_ne names the members) or the digest-folded log stream
(dlog_eq=0). A moved game whose lever-applied phases were
all census-equal is a BUG (the lever moved play the census says it should not).

For each moved game the FIRST lever-applied census-different phase is classified with census_classify.classify
(state differences) or as 'log only' (state equal, digest stream differs; log_classify's labels).
"""
import json
import os
import sys
from collections import Counter, defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import census_classify  # noqa: E402


def read_wins(d):
    out = {}
    for f in os.listdir(d):
        if not f.endswith('.wins'):
            continue
        key = f[:-5]
        for line in open(os.path.join(d, f)):
            p = line.split()
            if len(p) >= 2:
                out[(key, int(p[0]))] = tuple(p[1:])
    return out


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    nex = 3
    if '--examples' in sys.argv:
        nex = int(sys.argv[sys.argv.index('--examples') + 1])
    run, gt = read_wins(args[0]), read_wins(args[1])
    moved = {k for k in run if k in gt and run[k] != gt[k]}
    cfgs = {k[0] for k in run}
    missing = [k for k in gt if k[0] in cfgs and k not in run]
    recs = defaultdict(list)
    verdicts = Counter()
    for line in open(args[2]):
        try:
            r = json.loads(line)
        except ValueError:
            continue
        if '--step3b' in sys.argv and r.get('one') and r.get('depth', 0) > 0 and r.get('src') == 'commit':
            # Relabel a pre-step-3b census with step 3b's verdicts (AIEngine one_applier_verdict): a committed searched
            # plan with a breakpoint choice and no recorded continuation, a Combo Off route, or a breakpoint opener.
            v0, _, rest = r['one'].partition('+')
            nv = {'bp': 'apply-bp', 'combo': 'apply-combo'}.get(v0)
            if v0 == 'pinned' and r.get('rec', 0) == 0 and r.get('bpch', -1) >= 0:
                nv = 'apply-pinned'
            if nv:
                r['one'] = nv + ('+' + rest if rest else '')
        verdicts[(('d0' if r.get('src') == 'd0' else 'srch'), r.get('one', '-'))] += 1
        if r.get('job', '-') == '-':
            continue
        recs[(r['job'], r['gi'])].append(r)
    print('== lever verdicts (lever-OFF census, all phases incl. scenarios) ==')
    for (k, v), n in sorted(verdicts.items()):
        print('  %-5s %-9s %8d' % (k, v, n))
    print('\n== games: %d in run, %d moved, %d missing from run ==' % (len(run), len(moved), len(missing)))
    by_cls = Counter()
    by_cls_ex = defaultdict(list)
    bugs = []
    per_cfg = Counter()
    for k in sorted(moved):
        per_cfg[k[0]] += 1
        rs = sorted(recs.get(k, []), key=lambda r: (r['turn'], r['seq'], r['phase']))
        first = None
        for r in rs:
            if not r.get('one', '').split('+')[0].startswith('apply') or r.get('status') != 'done':
                continue
            if r.get('both_won') == 1:
                if r.get('dlog_eq', 1) == 0:
                    first = (r, ('log only (both won, digest stream differs)', 'L'))
                    break
                continue
            if r.get('equal') != 1:
                first = (r, census_classify.classify(r))
                break
            if r.get('full_eq', 1) != 1:
                first = (r, ('hidden state (fingerprint equal, GameState differs): ' + r.get('full_ne', '?'), 'H'))
                break
            if r.get('dlog_eq', 1) == 0:
                first = (r, ('log only (state equal, digest stream differs)', 'L'))
                break
        if first is None:
            bugs.append((k, rs))
            continue
        r, (cls, kind) = first
        tag = '%s kind %s  %s' % ('d0' if r['src'] == 'd0' else 'srch', kind, cls)
        by_cls[tag] += 1
        if len(by_cls_ex[tag]) < nex:
            by_cls_ex[tag].append((k, r))
    print('\n== moved games per config ==')
    for c, n in sorted(per_cfg.items(), key=lambda x: -x[1]):
        print('  %4d  %s' % (n, c))
    print('\n== moved games by FIRST lever-applied census difference ==')
    for tag, n in by_cls.most_common():
        print('%5d  %s' % (n, tag))
        for k, r in by_cls_ex[tag]:
            print('        e.g. %s gi=%d T%d %s src=%s plan: %s' % (k[0], k[1], r['turn'], r['phase'], r['src'],
                                                                  r.get('plan', '')[:160]))
            for d in r.get('diffs', [])[:3]:
                print('             %s: exec+[%s] apply+[%s]' % (d['f'], d['exec_only'][:110], d['apply_only'][:110]))
            if r.get('dlog_eq', 1) == 0 and not r.get('diffs'):
                print('             log exec : %s' % r.get('log_exec', '')[:300])
                print('             log apply: %s' % r.get('log_apply', '')[:300])
    print('\n== BUGS: moved games with NO census-different lever-applied phase: %d ==' % len(bugs))
    for k, rs in bugs[:50]:
        na = sum(1 for r in rs if r.get('one', '').split('+')[0].startswith('apply'))
        print('  %s gi=%d  census records=%d lever-applied=%d  run=%s gt=%s' % (k[0], k[1], len(rs), na, run[k], gt[k]))


if __name__ == '__main__':
    main()
