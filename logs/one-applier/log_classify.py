#!/usr/bin/env python3
"""One-applier STEP 1: classify the census's log-stream comparison (MTG_ONE_APPLY_CENSUS records with log_eq).

usage: log_classify.py <census.jsonl> [--examples N] [--fine]

For every phase the census compared (status done, a real logger attached), the executor's tapped event stream
(log_exec) and the stream the search's applier emitted on the copy through g_apply_logger (log_apply) are compared.
Headline: among FINGERPRINT-EQUAL phases (the census's `equal`), the share whose full stream is equal (log_eq) and
whose digest-folded stream is equal (dlog_eq; events prefixed "~" are log-only). Differences are classified by
event: an event on one side only is MISSING (exec only) or EXTRA (apply only); an exec-only and an apply-only event of
the same type and card number is a FORMAT difference (which part differs); equal multisets in a different order are
ORDER. A phase's class is the sorted set of its labels.
"""
import json, sys, collections

def deck_of(job):
    return job.rsplit('_smoke', 1)[0] if job != '-' else 'scenarios'

def split(s):
    return [e for e in s.split(' ;; ')] if s else []

def etype(e):
    return e.split(' ', 1)[0]

def enum(e):
    p = e.split(' ')
    return p[1] if len(p) > 1 else ''

def ename(e, fine):
    # a short readable tag: card name / ability for the fine key
    t = etype(e)
    if t in ('C', 'L', 'D', 'X'):
        p = e.split(' ')
        nm = ' '.join(p[2:])
        if t == 'C':
            nm = nm.split(' {')[0].split(' x=')[0].split(' (')[0]
        return nm[:40]
    if t in ('A', '~A'):
        return (e.split(' ', 2) + ['', ''])[2][:60] if fine else e.split(': ', 1)[-1].split(' ')[0][:30]
    if t == 'R':
        return e[2:].split(':', 1)[0][:40]
    return ''

def fmt_part(a, b):
    """Which part of a same-type, same-card event differs."""
    t = etype(a)
    if t == 'C':
        ma, mb = a.split(' x=')[0], b.split(' x=')[0]
        xa = (a.split(' x=') + [''])[1].split(' ')[0]
        xb = (b.split(' x=') + [''])[1].split(' ')[0]
        ta, tb = a.split(' t:')[1:], b.split(' t:')[1:]
        parts = []
        if ma != mb: parts.append('mana')
        if xa != xb: parts.append('x')
        if ta != tb: parts.append('targets')
        return '+'.join(parts) or 'other'
    if t == 'R':
        return 'source' if a.split(':', 1)[0] != b.split(':', 1)[0] else 'cards'
    return 'text'

def classify(ex, ap, fine):
    ce, ca = collections.Counter(ex), collections.Counter(ap)
    if ce == ca:
        return ('ORDER',), []
    eo = list((ce - ca).elements())
    ao = list((ca - ce).elements())
    labels, notes = set(), []
    used = [False] * len(ao)
    for e in eo:
        m = None
        for i, a in enumerate(ao):
            if not used[i] and etype(a) == etype(e) and enum(a) == enum(e):
                m = i; break
        if m is not None:
            used[m] = True
            labels.add(f'FORMAT {etype(e)}:{fmt_part(e, ao[m])}' + (f' [{ename(e, fine)}]' if fine else ''))
            notes.append(f'exec[{e[:140]}] apply[{ao[m][:140]}]')
        else:
            labels.add(f'MISSING {etype(e)} [{ename(e, fine)}]')
            notes.append(f'exec-only[{e[:160]}]')
    for i, a in enumerate(ao):
        if not used[i]:
            labels.add(f'EXTRA {etype(a)} [{ename(a, fine)}]')
            notes.append(f'apply-only[{a[:160]}]')
    return tuple(sorted(labels)), notes

def main():
    path = sys.argv[1]
    nex = int(sys.argv[sys.argv.index('--examples') + 1]) if '--examples' in sys.argv else 2
    fine = '--fine' in sys.argv
    tot = collections.Counter()
    per = collections.defaultdict(collections.Counter)
    cls = collections.Counter()
    clsdeck = collections.defaultdict(collections.Counter)
    ex = {}
    typecount = collections.Counter()
    finecount = collections.Counter()
    finedeck = collections.defaultdict(collections.Counter)
    for ln in open(path, errors='replace'):
        if not ln.startswith('{'):
            continue
        r = json.loads(ln)
        if r.get('status') != 'done' or 'log_eq' not in r:
            continue
        c = 'd0' if r['depth'] == 0 else 'srch'
        d = deck_of(r['job'])
        eq = bool(r['equal'])
        key = c + ('_eq' if eq else '_ne')
        tot[key + '_n'] += 1
        tot[key + '_log'] += r['log_eq']
        tot[key + '_dlog'] += r['dlog_eq']
        if not eq:
            continue
        p = per[(d, c)]
        p['n'] += 1; p['log'] += r['log_eq']; p['dlog'] += r['dlog_eq']
        if r['log_eq']:
            continue
        k, notes = classify(split(r.get('log_exec', '')), split(r.get('log_apply', '')), fine)
        for lab in k:
            typecount[(c, lab.split(' [')[0])] += 1
            finecount[(c, lab)] += 1
            finedeck[(c, lab)][d] += 1
        cls[(c,) + k] += 1
        clsdeck[(c,) + k][d] += 1
        lst = ex.setdefault((c,) + k, [])
        if len(lst) < nex:
            lst.append((r, notes))
    print('== headline: log-stream equality among census phases')
    for c in ('srch', 'd0'):
        for e in ('eq', 'ne'):
            n = tot[f'{c}_{e}_n']
            if n:
                print(f"{c:4s} fingerprint-{'equal' if e == 'eq' else 'diff '}: phases={n:8d}  log_eq={100*tot[f'{c}_{e}_log']/n:6.2f}%  "
                      f"digest-stream eq={100*tot[f'{c}_{e}_dlog']/n:6.2f}%")
    print('\n== per deck, fingerprint-equal phases: log_eq% / digest-stream eq%')
    for (d, c), p in sorted(per.items(), key=lambda kv: (kv[0][1], 100 * kv[1]['dlog'] / kv[1]['n'])):
        n = p['n']
        print(f"{d[:24]:24s} {c:4s} {n:7d} {100*p['log']/n:6.1f} {100*p['dlog']/n:6.1f}")
    print('\n== label counts (phase-level; a phase can carry several labels)')
    for (c, lab), v in sorted(typecount.items(), key=lambda kv: (kv[0][0], -kv[1])):
        print(f"{v:7d}  [{c}] {lab}")
    print('\n== top labels per source (phase-level; the unit a fix removes)')
    for c in ('srch', 'd0'):
        for (cc, lab), v in sorted(((k, v) for k, v in finecount.items() if k[0] == c), key=lambda kv: -kv[1])[:60]:
            print(f"{v:7d}  [{c}] {lab[:110]}   decks: " + ', '.join(f'{d}={n}' for d, n in finedeck[(c, lab)].most_common(4)))
    print('\n== classes among fingerprint-equal phases with a log difference (top 150 per source)')
    shown = collections.Counter()
    for k, v in sorted(cls.items(), key=lambda kv: (kv[0][0] != 'srch', -kv[1])):
        shown[k[0]] += 1
        if shown[k[0]] > 150:
            continue
        print(f"{v:7d}  [{k[0]}] {' + '.join(k[1:])}   decks: " + ', '.join(f'{d}={n}' for d, n in clsdeck[k].most_common(5)))
        for r, notes in ex[k]:
            print(f"          e.g. {r['job']} gi={r['gi']} T{r['turn']} {r['phase']} src={r['src']}")
            for n in notes[:4]:
                print(f"             {n}")

if __name__ == '__main__':
    main()
